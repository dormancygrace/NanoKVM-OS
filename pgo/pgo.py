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
import datetime
import hashlib
import json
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
    br = bridge.Bridge(args.port)
    print(f'Open https://{args.address}/ in a browser, sign in, and run this in its console:\n\n'
          f'    {br.console_line()}\n', flush=True)
    br.wait_for_tab()
    print('tab connected', flush=True)
    return dev, br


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
    # The commit the instrumented build was made from: the one checked out here (a recording names it).
    meta.update(component=comp.NAME, kind=comp.KIND, programs=build_ids, source=meta.get('source') or git('rev-parse', 'HEAD'),
                source_dirty=bool(git('status', '--porcelain', '--untracked-files=no')))
    meta_path.write_text(json.dumps(meta, indent=2) + '\n')

    dev, br = connect(args) if getattr(comp, 'BROWSER', True) else (device.Device(shlex.split(args.ssh)), None)
    ctx = Context(args, dev, br, host, audio_host)
    dev.save(comp.STATE + [comp.COUNTERS])
    try:
        dev.bind(bins)
        hook(comp, 'begin')(comp, ctx)
        for s in todo:
            print(f'== {s.name}: {s.describe}', flush=True)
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
            out = run_dir / 'scenarios' / s.name
            if out.exists():
                subprocess.run(['rm', '-rf', '--', str(out)], check=True)
            dev.fetch_dir(comp.COUNTERS, out / 'counters')
            if not any(p.is_file() and p.stat().st_size for p in (out / 'counters').rglob('*')):
                raise SystemExit(f'scenario {s.name} left no counters in {comp.COUNTERS}: is --build the instrumented '
                                 'build, and did its programs exit normally?')
            (out / 'result.json').write_text(json.dumps({'seconds': seconds, 'result': result,
                                                          'recorded': datetime.datetime.now(datetime.UTC).isoformat(timespec='seconds')},
                                                         indent=2, default=str) + '\n')
            print(f'   {seconds} s: {json.dumps(result, default=str)[:300]}', flush=True)
    finally:
        try:
            hook(comp, 'end')(comp, ctx)
            stop(comp, dev)
            dev.unbind()
            dev.restore()
            dev.cleanup(comp.COUNTERS)
            dev.service(comp.SERVICE, 'start')
            dev.wait_http()
            print('device restored', flush=True)
        finally:
            if br:
                br.stop()
    print(f'counters in {run_dir}/scenarios; next: pgo.py merge {comp.NAME} --run {run_dir}')


def scenario_profiles(comp, run_dir, tmp):
    """{scenario: its counters in the form merge takes} of a run (LLVM: .profraw files to one text profile)."""
    found = {}
    for s in comp.SCENARIOS:
        counters = run_dir / 'scenarios' / s.name / 'counters'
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
            found[s.name] = text
    return found


def merge(args):
    comp = components.load(args.component)
    run_dir = Path(args.run)
    meta = json.loads((run_dir / 'run.json').read_text())
    weights = {s.name: s.weight for s in comp.SCENARIOS}
    manifest_path = ROOT / comp.MANIFEST
    if args.to:
        # A trial: the profile and a copy of the manifest elsewhere, the component's own left as they are.
        Path(args.to).mkdir(parents=True, exist_ok=True)
        if manifest_path.exists():
            (Path(args.to) / 'manifest.json').write_text(manifest_path.read_text())
        manifest_path = Path(args.to) / 'manifest.json'
    target = manifest_path.parent / comp.PROFILE
    with tempfile.TemporaryDirectory() as tmp:
        found = scenario_profiles(comp, run_dir, tmp)
        missing = [s.name for s in comp.SCENARIOS if s.name not in found]
        if not found:
            raise SystemExit(f'{run_dir}: no scenario was recorded')
        used = {n: weights[n] for n in found}
        if comp.KIND == 'gcc':
            merged = Path(tmp) / 'merged'
            totals, scale = profiles.merge_gcc(found, used, merged)
            stats = profiles.gcc_stats(merged)
            # As the build unpacks it: ./NAME.gcda, sorted, no owner or time (the same counters, the same file).
            with tarfile.open(Path(tmp) / 'p.tar', 'w', format=tarfile.GNU_FORMAT) as t:
                t.add(merged, arcname='.', recursive=False, filter=_plain)
                for f in sorted(merged.iterdir()):
                    t.add(f, arcname='./' + f.name, filter=_plain)
            subprocess.run(['xz', '-9', '-f', '-T1', str(Path(tmp) / 'p.tar')], check=True)
            shutil.move(str(Path(tmp, 'p.tar.xz')), str(target))
        else:
            merged = Path(tmp) / 'merged.proftext'
            totals, scale = profiles.merge_llvm(found, used, merged)
            stats = profiles.llvm_stats(merged)
            subprocess.run(['xz', '-9', '-f', '-T1', str(merged)], check=True)
            shutil.move(str(merged) + '.xz', str(target))
    results = {n: json.loads((run_dir / 'scenarios' / n / 'result.json').read_text()) for n in found}
    manifest = json.loads(manifest_path.read_text()) if manifest_path.exists() else {}
    manifest.update({
        'component': comp.NAME,
        'kind': comp.KIND,
        'profile': comp.PROFILE,
        'recorded': {
            'source': meta['source'],
            'source_dirty': meta.get('source_dirty'),
            'build': meta['programs'],
            'scenarios': {n: {'weight': used[n], 'seconds': results[n]['seconds'], 'counts': totals[n],
                              'scale': round(scale[n], 6)} for n in sorted(found)},
            'not_recorded': missing,
            'functions': stats['functions'],
            'functions_ran': stats['functions_ran'],
            'sha256': sha256(target),
        },
    })
    manifest_path.write_text(json.dumps(manifest, indent=2) + '\n')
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
    dev, br = connect(args) if getattr(comp, 'BROWSER', True) else (device.Device(shlex.split(args.ssh)), None)
    ctx = Context(args, dev, br, host, audio_host)
    watched = getattr(comp, 'MEASURED', comp.PROCESSES)
    rows = []
    dev.save(comp.STATE + [comp.COUNTERS])
    try:
        for r in range(args.rounds):
            order = list(range(len(builds)))
            order = order[r % len(order):] + order[:r % len(order)]
            for b in order:
                stop(comp, dev)
                dev.unbind()
                dev.bind(builds[b])
                hook(comp, 'begin')(comp, ctx)
                for s in todo:
                    hook(comp, 'before')(comp, ctx)
                    dev.sampler_start(watched)
                    t0 = time.monotonic()
                    result = s.run(ctx)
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
                hook(comp, 'end')(comp, ctx)
    finally:
        try:
            stop(comp, dev)
            dev.unbind()
            dev.restore()
            dev.cleanup(comp.COUNTERS)
            dev.service(comp.SERVICE, 'start')
            dev.wait_http()
        finally:
            if br:
                br.stop()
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
    print(f'{comp.NAME} ({comp.KIND}): {comp.MANIFEST}')
    total = sum(s.weight for s in comp.SCENARIOS)
    for s in comp.SCENARIOS:
        needs = f' [needs {", ".join(sorted(s.needs))}]' if s.needs else ''
        print(f'  {s.name:16} {s.weight / total:6.1%}  {s.describe}{needs}')
    m = ROOT / comp.MANIFEST
    if m.exists():
        rec = json.loads(m.read_text()).get('recorded') or {}
        print(f"last recorded on {rec.get('source', '?')[:12]}: {len(rec.get('scenarios', {}))} scenarios, "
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
