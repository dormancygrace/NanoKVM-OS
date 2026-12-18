#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""pgo.py: records, merges and checks the execution profiles of our components (pgo/README.md).

  pgo.py record  COMPONENT --ssh CMD --address HOST --build DIR --run DIR [--usb-host H] [--audio-host H] ...
  pgo.py merge   COMPONENT --run DIR       the run's scenarios, normalized and weighted, into the component's
                                           profile and manifest
  pgo.py measure COMPONENT --ssh CMD --address HOST --build A --build B ... --only SCENARIOS [--rounds N]
  pgo.py fit     DIR...                    the profile-fit.json files of builds below DIR, as a Markdown table
  pgo.py show    COMPONENT                 the scenarios, their weights and needs, and the last recording
"""

import argparse
import ctypes
import datetime
import hashlib
import json
import os
import shlex
import shutil
import signal
import statistics
import subprocess
import sys
import tarfile
import tempfile
import time
import traceback
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(HERE))

import bridge  # noqa: E402
import components  # noqa: E402
import device  # noqa: E402
import hosts  # noqa: E402
import profiles  # noqa: E402


class Context:
    """What a scenario works with."""

    def __init__(self, args, dev, br, host, audio_host):
        self.args, self.device, self.bridge, self.host, self.audio_host = args, dev, br, host, audio_host


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def git(*args):
    return subprocess.run(['git', '-C', str(ROOT), *args], capture_output=True, text=True).stdout.strip()


def chosen(comp, args, have):
    """The scenarios to run: those asked for (--only, --skip) whose needs are met; and the others, with why not."""
    only = set(args.only.split(',')) if args.only else None
    skip = set(args.skip.split(',')) if args.skip else set()
    known = {s.name for s in comp.SCENARIOS}
    for name in (only or set()) | skip:
        if name not in known:
            raise SystemExit(f'{comp.NAME} has no scenario {name}: {", ".join(sorted(known))}')
    run, left = [], {}
    for s in comp.SCENARIOS:
        if (only and s.name not in only) or s.name in skip:
            continue
        missing = s.needs - have
        if missing:
            left[s.name] = 'needs ' + ', '.join(sorted(missing))
        else:
            run.append(s)
    return run, left


def needs_met(args, host, audio_host, comp):
    have = set(host.can) - {'audio'}
    if 'audio' in audio_host.can:
        have.add('audio')
    have |= set(getattr(args, 'with_', None) or [])
    if hasattr(comp, 'available'):
        have |= comp.available(args)
    return have


def connect(args):
    dev = device.Device(shlex.split(args.ssh))
    br = bridge.Bridge(args.port, origin=f'https://{args.address}')
    print(f'Open https://{args.address}/ in a browser, sign in, and run this in its console:\n\n'
          f'    {br.console_line()}\n', flush=True)
    br.wait_for_tab()
    print('tab connected', flush=True)
    return dev, br


def browser(comp, todo):
    """Whether the scenarios need a browser tab: the component's BROWSER, or a function of the scenarios."""
    b = getattr(comp, 'BROWSER', True)
    return b(todo) if callable(b) else b


def programs(comp, build):
    found = {}
    for target, names in comp.PROGRAMS.items():
        # A tuple: the names it may have, the instrumented build's first (record) or the optimized one's (measure).
        # None among them: optional (the installed program stays when the build has none).
        names = names if isinstance(names, tuple) else (names,)
        path = next((Path(build) / n for n in names if n and (Path(build) / n).exists()), None)
        if not path:
            if None in names:
                continue
            raise SystemExit(f'{Path(build) / names[0]}: not in the build')
        found[target] = path
    return found


def stop(comp, dev):
    dev.service(comp.SERVICE, 'stop')
    for p in comp.PROCESSES:
        dev.wait_gone(p)


def restart(comp, dev):
    stop(comp, dev)
    dev.service(comp.SERVICE, 'start')
    dev.wait_http()
    time.sleep(3)


# A component runs under its service by default: each scenario starts it afresh with empty counters and stops it
# at the end, which writes them. A component may replace these (begin, before, after, end).
def default_before(comp, ctx):
    stop(comp, ctx.device)
    ctx.device.run(f'rm -rf {comp.COUNTERS} && mkdir -p {comp.COUNTERS}')
    ctx.device.service(comp.SERVICE, 'start')
    ctx.device.wait_http()
    time.sleep(3)


def default_after(comp, ctx):
    stop(comp, ctx.device)


def teardown(steps):
    """Runs each (name, function) in order, every one even when one before failed; then raises the first failure."""
    failed = []
    for name, f in steps:
        try:
            f()
        except BaseException as e:  # noqa: BLE001 (a later step must still run)
            print(f'cleanup: {name} failed: {e}', file=sys.stderr, flush=True)
            failed.append(e)
    if failed:
        raise failed[0]


def session_end(comp, dev, br, begun):
    """Puts the device back as it was: the component's end hook (if begin ran), the service stopped, the programs
    unmounted, the run's counters removed, the saved state restored, the staging area removed, the service started.
    The saved state stays on this computer if it could not be restored."""
    ctx = begun
    steps = []
    # Without a whole snapshot nothing was changed on the device (save() comes before anything else), and nothing
    # there is touched: its settings, counters and service stay as they are.
    if dev.saved is not None:
        steps += [
            ('sampler', dev.sampler_kill),
            ('end', lambda: ctx and hook(comp, 'end')(comp, ctx)),
            ('stop', lambda: stop(comp, dev)),
            ('unbind', dev.unbind),
            ('counters', lambda: dev.remove_counters(comp.COUNTERS)),
            ('restore', dev.restore),
            ('staging', dev.cleanup),
            ('start', lambda: (dev.service(comp.SERVICE, 'start'), dev.wait_http())),
        ]
    steps += [('lock', dev.unlock), ('bridge', lambda: br and br.stop())]
    teardown(steps)


def hook(comp, name):
    return getattr(comp, name, None) or {'before': default_before, 'after': default_after}.get(name) or (lambda c, x: None)


def record(args):
    comp = components.load(args.component)
    host, audio_host = hosts.make(args.usb_host), hosts.make(args.audio_host or args.usb_host)
    have = needs_met(args, host, audio_host, comp)
    todo, left = chosen(comp, args, have)
    for name, why in left.items():
        print(f'skipped {name}: {why}')
    if not todo:
        raise SystemExit('no scenario to run')
    run_dir = Path(args.run)
    (run_dir / 'scenarios').mkdir(parents=True, exist_ok=True)
    bins = programs(comp, args.build)
    meta_path = run_dir / 'run.json'
    meta = json.loads(meta_path.read_text()) if meta_path.exists() else {}
    build_ids = {t: sha256(p) for t, p in bins.items()}
    if meta and meta.get('programs') != build_ids:
        raise SystemExit(f'{run_dir} holds counters of another build: a run is one instrumented build')
    recover_old(run_dir, comp.SCENARIOS)
    # The commit the instrumented build was made from, and whether the checkout had changes then: taken when the
    # run starts with its build and kept as they are for every later part of the run (the same build; what is
    # checked out now says nothing about how that build was made).
    if not meta:
        meta = dict(component=comp.NAME, kind=comp.KIND, programs=build_ids, source=git('rev-parse', 'HEAD'),
                    source_dirty=bool(git('status', '--porcelain', '--untracked-files=no')))
        meta_path.write_text(json.dumps(meta, indent=2) + '\n')

    dev, br = connect(args) if browser(comp, todo) else (device.Device(shlex.split(args.ssh)), None)
    ctx = Context(args, dev, br, host, audio_host)
    dev.lock()
    begun = None
    try:
        dev.save(comp.STATE + [comp.COUNTERS])
        dev.bind(bins)
        begun = ctx
        hook(comp, 'begin')(comp, ctx)
        for s in todo:
            print(f'== {s.name}: {s.describe}', flush=True)
            ctx.scenario = s
            hook(comp, 'before')(comp, ctx)
            t0 = time.monotonic()
            try:
                result = s.run(ctx)
            except Exception as e:
                traceback.print_exc()
                raise SystemExit(f'scenario {s.name} failed: {e}')
            seconds = round(time.monotonic() - t0, 1)
            # The counters are written as the programs exit.
            hook(comp, 'after')(comp, ctx)
            # The new recording is made whole beside the previous one, which it replaces only then: a recording that
            # fails leaves the last good one to merge.
            out = run_dir / 'scenarios' / s.name
            new = Path(tempfile.mkdtemp(prefix=f'.{s.name}.', dir=run_dir / 'scenarios'))
            try:
                dev.fetch_dir(comp.COUNTERS, new / 'counters')
                if not any(p.is_file() and p.stat().st_size for p in (new / 'counters').rglob('*')):
                    raise SystemExit(f'scenario {s.name} left no counters in {comp.COUNTERS}: is --build the '
                                     'instrumented build, and did its programs exit normally?')
                (new / 'result.json').write_text(json.dumps({'seconds': seconds, 'result': result,
                                                             'recorded': datetime.datetime.now(datetime.UTC).isoformat(timespec='seconds')},
                                                            indent=2, default=str) + '\n')
                replace_dir(new, out)
            finally:
                if new.exists():
                    shutil.rmtree(new)
            print(f'   {seconds} s: {json.dumps(result, default=str)[:300]}', flush=True)
    finally:
        session_end(comp, dev, br, begun)
        print('device restored', flush=True)
    print(f'counters in {run_dir}/scenarios; next: pgo.py merge {comp.NAME} --run {run_dir}')


def _exchange(a, b):
    """Swaps two directory entries atomically (renameat2 RENAME_EXCHANGE): at every moment each name holds a whole
    recording."""
    libc = ctypes.CDLL(None, use_errno=True)
    AT_FDCWD, RENAME_EXCHANGE = -100, 2
    if libc.renameat2(AT_FDCWD, os.fsencode(a), AT_FDCWD, os.fsencode(b), RENAME_EXCHANGE) != 0:
        e = ctypes.get_errno()
        raise OSError(e, os.strerror(e), str(a))


def replace_dir(new, out):
    """new in place of out (same file system). With out present the two are exchanged in one step, then the
    previous recording (now at new) is removed: an interruption leaves either the previous or the new recording at
    out, never neither."""
    if out.exists():
        _exchange(new, out)
        shutil.rmtree(new)
    else:
        new.rename(out)


def recover_old(run_dir, scenarios):
    """Restore a missing scenario from the previous recorder's backup. An existing destination takes priority."""
    for scenario in scenarios:
        target = run_dir / 'scenarios' / scenario.name
        old = target.with_name(f'.{scenario.name}.old')
        if os.path.lexists(target) or old.is_symlink():
            continue
        if (old / 'result.json').is_file() and (old / 'counters').is_dir():
            old.rename(target)
            print(f'recovered {target} from an interrupted recording', flush=True)


def scenario_profiles(comp, run_dir, tmp, part=None):
    """{scenario: its counters in the form merge takes} of a run (LLVM: .profraw files to one text profile). part:
    the counters of one part only (a subdirectory), and only the scenarios that ran it."""
    found = {}
    for s in comp.SCENARIOS:
        counters = run_dir / 'scenarios' / s.name / 'counters'
        if part:
            counters = counters / part
            # A program that loaded the library but never called it writes counters that are all zero.
            if not counters.is_dir() or not profiles.gcc_stats(counters)['total']:
                continue
        if not counters.is_dir():
            continue
        if comp.KIND == 'gcc':
            found[s.name] = counters
        else:
            raw = sorted(counters.rglob('*.profraw'))
            if not raw:
                continue
            text = Path(tmp) / f'{s.name}.proftext'
            subprocess.run([profiles.tool('llvm', 'llvm-profdata'), 'merge', '--text', '-o', str(text), *map(str, raw)],
                           check=True)
            # A component whose static functions are named by the build's absolute paths makes them relative here
            # (its build puts its own paths back).
            if hasattr(comp, 'portable_names'):
                text.write_text(comp.portable_names(text.read_text()))
            found[s.name] = text
    return found


def parts(comp):
    """{part: (manifest, profile file name)}: one profile per part of a component with PARTS (its counters in a
    subdirectory of that name), else the component's one (part None)."""
    return getattr(comp, 'PARTS', None) or {None: (comp.MANIFEST, comp.PROFILE)}


def merge(args):
    """The run's scenarios into the profile and its manifest (each part's). Everything is checked and both files are
    made first: the previous profile and manifest stay as they were unless the new pair is complete."""
    comp = components.load(args.component)
    run_dir = Path(args.run)
    meta = json.loads((run_dir / 'run.json').read_text())
    recover_old(run_dir, comp.SCENARIOS)
    for part, (manifest, profile) in parts(comp).items():
        merge_part(comp, run_dir, meta, part, manifest, profile, args.to and Path(args.to) / (part or ''))


def merge_part(comp, run_dir, meta, part, manifest, profile, to):
    weights = {s.name: s.weight for s in comp.SCENARIOS}
    manifest_path = ROOT / manifest
    old_manifest = manifest_path.read_text() if manifest_path.exists() else None
    if to:
        # A trial: the profile and a copy of the manifest elsewhere, the component's own left as they are.
        Path(to).mkdir(parents=True, exist_ok=True)
        manifest_path = Path(to) / 'manifest.json'
    target = manifest_path.parent / profile
    # Time (WEIGHTING = 'time'): each scenario's counters over the seconds it ran, times its weight, for libraries
    # that serve many programs: a scenario that hardly used the library adds little, as on the device. Otherwise
    # each scenario's counters are first brought to the same total (one program, busy throughout).
    by_time = getattr(comp, 'WEIGHTING', 'total') == 'time'
    with tempfile.TemporaryDirectory(dir=manifest_path.parent) as tmp:
        found = scenario_profiles(comp, run_dir, tmp, part)
        if not found:
            if part:
                print(f'{part}: no scenario ran it; its profile is left as it was')
                return
            raise SystemExit(f'{run_dir}: no scenario was recorded')
        missing = [s.name for s in comp.SCENARIOS if s.name not in found]
        # Each recorded scenario: its result (it passed its own checks) and a weight that counts.
        results = {}
        for n in found:
            rp = run_dir / 'scenarios' / n / 'result.json'
            if not rp.is_file():
                raise SystemExit(f'{rp}: missing; the scenario did not finish: record it again')
            results[n] = json.loads(rp.read_text())
            if weights[n] <= 0:
                raise SystemExit(f'scenario {n} has weight {weights[n]}')
        used = {n: weights[n] for n in found}
        staged = Path(tmp) / profile
        if comp.KIND == 'gcc':
            merged = Path(tmp) / 'merged'
            totals, scale = profiles.merge_gcc(found, used, merged,
                                               {n: results[n]['seconds'] for n in found} if by_time else None)
            stats = profiles.gcc_stats(merged)
            # As the build unpacks it: ./NAME.gcda, sorted, no owner or time (the same counters, the same file).
            with tarfile.open(Path(tmp) / 'p.tar', 'w', format=tarfile.GNU_FORMAT) as t:
                t.add(merged, arcname='.', recursive=False, filter=_plain)
                for f in sorted(merged.iterdir()):
                    t.add(f, arcname='./' + f.name, filter=_plain)
            subprocess.run(['xz', '-9', '-f', '-T1', str(Path(tmp) / 'p.tar')], check=True)
            Path(tmp, 'p.tar.xz').rename(staged)
        else:
            merged = Path(tmp) / 'merged.proftext'
            totals, scale = profiles.merge_llvm(found, used, merged)
            stats = profiles.llvm_stats(merged)
            subprocess.run(['xz', '-9', '-f', '-T1', str(merged)], check=True)
            Path(str(merged) + '.xz').rename(staged)
        empty = [n for n in found if not totals.get(n)]
        if empty:
            raise SystemExit(f'scenarios without counts: {", ".join(empty)}')
        manifest = json.loads(old_manifest) if old_manifest else {}
        manifest.update({
            'component': comp.NAME + (f'/{part}' if part else ''),
            'kind': comp.KIND,
            'profile': profile,
            'weighting': 'time' if by_time else 'total',
            'recorded': {
                'source': meta['source'],
                'source_dirty': meta.get('source_dirty'),
                'build': meta['programs'],
                'scenarios': {n: {'weight': round(used[n], 3), 'seconds': results[n]['seconds'], 'counts': totals[n],
                                  'scale': round(scale[n], 6)} for n in sorted(found)},
                'not_recorded': missing,
                'functions': stats['functions'],
                'functions_ran': stats['functions_ran'],
                'sha256': sha256(staged),
            },
        })
        staged_manifest = Path(tmp) / 'manifest.json'
        staged_manifest.write_text(json.dumps(manifest, indent=2) + '\n')
        # Both in place (same file system: renames). Should the second fail, the first is put back.
        backup = Path(tmp) / 'previous-profile'
        had = target.exists()
        if had:
            os.link(target, backup)
        os.replace(staged, target)
        try:
            os.replace(staged_manifest, manifest_path)
        except BaseException:
            if had:
                os.replace(backup, target)
            else:
                target.unlink()
            raise
    print(f'{target}: {stats["functions_ran"]} of {stats["functions"]} functions ran; '
          f'{len(found)} scenarios' + (f', not recorded: {", ".join(missing)}' if missing else ''))
    print(f'{manifest_path} updated')


def _plain(info):
    info.uid = info.gid = 0
    info.uname = info.gname = ''
    info.mtime = 0
    return info


def work_done(result):
    """A scenario's amount of work, from what it saw: (amount, unit) or (None, 'second')."""
    if isinstance(result, dict):
        if result.get('frames'):
            return result['frames'] / 100, '100 frames'
        video = result.get('video')
        if isinstance(video, dict) and video.get('frames'):
            return video['frames'] / 100, '100 frames'
        if result.get('megabytes'):
            return result['megabytes'], 'MB'
    return None, 'second'


def usage(samples, program):
    """CPU ticks (summed per-interval increases: a process that ends within the window still counts), seconds
    covered, and memory in kB while it ran: RSS mean and peak, RssAnon (heap) peak, RssFile (code) mean."""
    rows = [x for x in samples if x[1] == program]
    if len(rows) < 2:
        return None
    ticks = sum(max(0, b[2] - a[2]) for a, b in zip(rows, rows[1:]))
    seconds = rows[-1][0] - rows[0][0]
    live = [x for x in rows if x[3]] or [(0, '', 0, 0, 0, 0)]
    return {'ticks': ticks, 'seconds': round(seconds, 1), 'rss_mean': round(statistics.mean(x[3] for x in live)),
            'rss_peak': max(x[3] for x in live), 'anon_peak': max(x[4] for x in live),
            'file_mean': round(statistics.mean(x[5] for x in live))}


def measure(args):
    """CPU and memory of the component's programs over the same scenarios with each build, in rounds of rotated
    order (pgo/README.md, "The optimization level")."""
    comp = components.load(args.component)
    host, audio_host = hosts.make(args.usb_host), hosts.make(args.audio_host or args.usb_host)
    todo, left = chosen(comp, args, needs_met(args, host, audio_host, comp))
    for name, why in left.items():
        print(f'skipped {name}: {why}')
    builds = [programs(comp, b) for b in args.build]
    dev, br = connect(args) if browser(comp, todo) else (device.Device(shlex.split(args.ssh)), None)
    ctx = Context(args, dev, br, host, audio_host)
    watched = getattr(comp, 'MEASURED', comp.PROCESSES)
    rows = []
    dev.lock()
    begun = None
    try:
        dev.save(comp.STATE + [comp.COUNTERS])
        for r in range(args.rounds):
            order = list(range(len(builds)))
            order = order[r % len(order):] + order[:r % len(order)]
            for b in order:
                stop(comp, dev)
                dev.unbind()
                dev.bind(builds[b])
                begun = ctx
                hook(comp, 'begin')(comp, ctx)
                for s in todo:
                    ctx.scenario = s
                    hook(comp, 'before')(comp, ctx)
                    dev.sampler_start(watched)
                    t0 = time.monotonic()
                    try:
                        result = s.run(ctx)
                    finally:
                        seconds = time.monotonic() - t0
                        samples = dev.sampler_stop()
                    hook(comp, 'after')(comp, ctx)
                    amount, unit = work_done(result)
                    for program in watched:
                        u = usage(samples, program)
                        if not u:
                            continue
                        rows.append(dict(u, round=r, build=b, scenario=s.name, program=program,
                                         amount=amount or seconds, unit=unit))
                        print(f'round {r} build {b} {s.name} {program}: {u["ticks"]} ticks, RSS {u["rss_mean"]} kB '
                              f'(peak {u["rss_peak"]}, heap peak {u["anon_peak"]}, code {u["file_mean"]}), '
                              f'{amount or seconds:.1f} {unit}', flush=True)
                begun = None
                hook(comp, 'end')(comp, ctx)
    finally:
        session_end(comp, dev, br, begun)
    if args.out:
        Path(args.out).write_text(json.dumps(rows, indent=2, default=str) + '\n')
    report(rows, todo, watched, args.build)


def report(rows, todo, watched, builds):
    """Medians over the rounds, for each scenario and program: CPU ticks per unit of work (range), RSS mean / peak,
    heap (RssAnon) peak and code (RssFile) mean, in MB."""
    med = statistics.median
    print('\n| scenario | program | ' + ' | '.join(f'build {i}: CPU ticks/unit; RSS mean/peak, heap, code MB' for i in range(len(builds))) + ' |')
    print('|---|---|' + '---|' * len(builds))
    for s in todo:
        for program in watched:
            cells, unit = [], ''
            for b in range(len(builds)):
                v = [x for x in rows if x['build'] == b and x['scenario'] == s.name and x['program'] == program
                     and (x['ticks'] or x['rss_peak'])]  # a program that did not run in the scenario
                if not v:
                    cells.append('-')
                    continue
                unit = v[0]['unit']
                per = [x['ticks'] / x['amount'] for x in v]
                mb = lambda key: med([x[key] for x in v]) / 1024
                cells.append(f'{med(per):.2f} ({min(per):.2f}-{max(per):.2f}); '
                             f'{mb("rss_mean"):.1f}/{mb("rss_peak"):.1f}, {mb("anon_peak"):.1f}, {mb("file_mean"):.1f}')
            if any(c != '-' for c in cells):
                print(f'| {s.name} | {program} (per {unit}) | ' + ' | '.join(cells) + ' |')
    print('\nBuilds: ' + ', '.join(f'{i}: {b}' for i, b in enumerate(builds)))


def fit(args):
    """The profile-fit.json files the builds below the directories wrote, as a table (the CI comment)."""
    rows = []
    for d in args.dirs:
        for f in sorted(Path(d).rglob('profile-fit.json')):
            rows.append(json.loads(f.read_text()))
    if not rows:
        return
    print('### Execution profiles\n')
    print('| component | profile recorded on | functions without counts | units without a profile | moved lines only |')
    print('|---|---|---|---|---|')
    for r in rows:
        flag = ' ⚠️ record again' if r.get('stale') else ''
        print(f"| {r['component']} | {r.get('recorded', '?')} | {r.get('dropped', 0)}{flag} | "
              f"{r.get('units_without_profile', '-')} | {r.get('moved', '-')} |")
    print('\nA function without counts is compiled as code that never ran (pgo/README.md, "When to record again").\n')


def show(args):
    comp = components.load(args.component)
    print(f'{comp.NAME} ({comp.KIND}): ' + ', '.join(m for m, _ in parts(comp).values()))
    total = sum(s.weight for s in comp.SCENARIOS)
    for s in comp.SCENARIOS:
        needs = f' [needs {", ".join(sorted(s.needs))}]' if s.needs else ''
        print(f'  {s.name:16} {s.weight / total:6.1%}  {s.describe}{needs}')
    for part, (manifest, _) in parts(comp).items():
        m = ROOT / manifest
        if m.exists():
            rec = json.loads(m.read_text()).get('recorded') or {}
            print(f"{part + ': ' if part else ''}last recorded on {rec.get('source', '?')[:12]}: "
                  f"{len(rec.get('scenarios', {}))} scenarios, "
                  f"not recorded: {', '.join(rec.get('not_recorded', [])) or 'none'}")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest='command', required=True)

    def device_options(q):
        q.add_argument('component', choices=components.NAMES)
        q.add_argument('--ssh', required=True, help='the command that runs a shell command on the device as root, '
                       'e.g. "ssh root@192.168.1.20"')
        q.add_argument('--address', required=True, help='the device address the browser and RTSP client use')
        q.add_argument('--usb-host', default='none', help='ssh:USER@HOST[:PORT] (a Linux computer the NanoKVM is '
                       'attached to), windows (this computer, audio only) or none')
        q.add_argument('--audio-host', help='the host that plays into the NanoKVM (default: --usb-host)')
        q.add_argument('--only', help='these scenarios only (comma-separated)')
        q.add_argument('--skip', help='not these scenarios')
        q.add_argument('--with', dest='with_', type=lambda v: v.split(','), default=[],
                       help='what the device offers for scenarios that need it: agent, ocr, rustdesk')
        q.add_argument('--port', type=int, default=0, help='the local port for the browser tab (default: any)')
        for name in components.NAMES:
            mod = components.load(name)
            if hasattr(mod, 'options'):
                mod.options(q)

    q = sub.add_parser('record')
    device_options(q)
    q.add_argument('--build', required=True, help='the output directory of the instrumented build')
    q.add_argument('--run', required=True, help='where the scenarios\' counters go (one directory per run)')
    q.set_defaults(func=record)

    q = sub.add_parser('merge')
    q.add_argument('component', choices=components.NAMES)
    q.add_argument('--run', required=True)
    q.add_argument('--to', help='write the profile and manifest to this directory instead of the component\'s')
    q.set_defaults(func=merge)

    q = sub.add_parser('measure')
    device_options(q)
    q.add_argument('--build', action='append', required=True, help='an optimized build (give two or more)')
    q.add_argument('--rounds', type=int, default=3)
    q.add_argument('--out', help='the samples as JSON')
    q.set_defaults(func=measure)

    q = sub.add_parser('fit')
    q.add_argument('dirs', nargs='+')
    q.set_defaults(func=fit)

    q = sub.add_parser('show')
    q.add_argument('component', choices=components.NAMES)
    q.set_defaults(func=show)

    args = p.parse_args()
    # Stopped from outside (SIGTERM, or SIGINT, which a shell's background job ignores): the device is put back by
    # the finally blocks, as on an error.
    def stop_here(signum, frame):
        raise KeyboardInterrupt(f'signal {signum}')
    signal.signal(signal.SIGTERM, stop_here)
    signal.signal(signal.SIGINT, stop_here)
    args.func(args)


if __name__ == '__main__':
    main()
