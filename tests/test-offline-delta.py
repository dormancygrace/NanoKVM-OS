#!/usr/bin/env python3
"""Public release baselines and constrained offline dependency solving."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import offline_delta as delta


def release(tag, *, draft=False):
    return {'tag_name': tag, 'published_at': '2026-01-01', 'draft': draft}


# Pages-only v5.0.2 has no public release. v5.0.3 must work from v5.0.1.
releases = [release('v4.3.2'), release('v5.0.1'), release('v5.0.3-beta'), release('v5.0.3', draft=True)]
assert [r['tag_name'] for r in delta.supported_bases(releases, 'v5.0.3')] == ['v5.0.1']
assert not delta.supported_bases(releases, 'v5.0.3-beta.1')
assert not delta.supported_bases(releases, 'v5.0.0')
releases += [release(t) for t in ('v5.1.2', 'v5.4.0', 'v5.3.0', 'v5.4.1-beta')]
# The first release of a major updates the last one of the major before.
assert [r['tag_name'] for r in delta.supported_bases(releases, 'v6.0.0')] == ['v5.4.0']
assert [r['tag_name'] for r in delta.supported_bases(releases + [release('v6.0.0')], 'v29.1.3')] == ['v6.0.0']
assert [r['tag_name'] for r in delta.supported_bases(releases, 'v6.0.0', 'v5.3.0')] == ['v5.3.0', 'v5.4.0']
for invalid in ('v4.3.2', 'v5.4.1-beta', 'v5.9.9', 'v6.0.0'):
    try:
        delta.supported_bases(releases, 'v6.0.0', invalid)
    except ValueError:
        pass
    else:
        raise AssertionError(f'accepted invalid minimum: {invalid}')


with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    plan = work/'plan'
    for action in ('Purging', 'Downgrading', 'Replacing', 'Unknown'):
        plan.write_text(f'(1/1) {action} example (1.0-r0)\n')
        try:
            delta.plan_changes(plan)
        except ValueError:
            pass
        else:
            raise AssertionError(f'accepted {action}')
    # APK's selected version can be lower than the most recent version in
    # the stock target image. Unrelated package changes are never roots.
    base = {n: {'V': '1.0-r0'} for n in ('nanokvm-release', 'unrelated', 'provider', 'minimum')}
    target = dict.fromkeys(base, '2.0-r0')
    assert delta.roots_for(base, target) == ['nanokvm-release=2.0-r0']
    image = {'nanokvm-release': '5.4.0-r0', **dict.fromkeys(delta.ADDONS, '1.1.0-r1')}
    assert set(delta.component_minimums(image)) == {'nanokvm-release'}
    assert len(delta.roots_for({}, image)) == len(image)
    if len(sys.argv) > 1:
        apk = sys.argv[1]

        def run(*args):
            return subprocess.check_output([apk, *map(str, args)], text=True)

        def package(name, version, **fields):
            path = work/f'{name}-{version}.apk'
            args = ['mkpkg', '--output', path]
            for key, value in dict(name=name, version=version, arch='riscv64', **fields).items():
                args.extend(['--info', f'{key}:{value}'])
            run(*args)
            return path

        root = work/'root'
        (root/'lib/apk/db').mkdir(parents=True)
        (root/'etc/apk').mkdir(parents=True)
        (root/'etc/apk/world').write_text('nanokvm-release\nunrelated\n')
        installed = [package(n, '1.0-r0', **({'provides': 'virtual=1'} if n == 'provider' else {}))
                     for n in base]
        old = work/'old.adb'
        run('--allow-untrusted', 'mkndx', '-o', old, *installed)
        old_records = [delta.index_record(p) for p in json.loads(run('--allow-untrusted', 'adbdump', '--format=json', old))['packages']]
        (root/'lib/apk/db/installed').write_text(delta.db_text({r['P']: r for r in old_records}))
        # The new release requires both the existing virtual provider and an
        # upgraded transitive dependency of newdep. Only the latter must move.
        available = [package('nanokvm-release', '2.0-r0', depends='virtual>=1 newdep'),
                     package('newdep', '1.0-r0', depends='minimum>=2'),
                     package('minimum', '2.0-r0'), package('provider', '2.0-r0', provides='virtual=2'),
                     package('unrelated', '2.0-r0')]
        index = work/'Packages.adb'
        run('--allow-untrusted', 'mkndx', '-o', index, *available)
        plan.write_text(run('--arch', 'riscv64', '--allow-untrusted', '--no-network', '--root', root,
                            '--repositories-file=/dev/null', '--repository=' + str(index),
                            'add', '--simulate', *delta.roots_for(base, target)))
        assert delta.plan_changes(plan) == {'newdep': '1.0-r0', 'minimum': '2.0-r0', 'nanokvm-release': '2.0-r0'}

print('Offline release delta tests passed')
