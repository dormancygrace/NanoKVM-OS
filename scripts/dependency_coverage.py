"""Offline inventory and coverage contracts. Never execute package manifests."""
import json
from pathlib import Path
import re
import subprocess


def tracked_files(root):
    return subprocess.check_output(['git', '-C', str(root), 'ls-files'], text=True).splitlines()


def dependabot_directories(text):
    result = {}
    for block in re.split(r'^  - package-ecosystem: ', text, flags=re.M)[1:]:
        ecosystem = block.splitlines()[0].strip().strip('"\'')
        target = re.search(r'^    target-branch: (\S+)$', block, re.M)
        if target and target[1].strip('"\'') != 'main':
            continue
        directories = re.findall(r'^    directory: (\S+)$', block, re.M)
        match = re.search(r'^    directories:\n((?:      - [^\n]+\n)+)', block, re.M)
        if match:
            directories += re.findall(r'^      - (\S+)$', match[1], re.M)
        if not directories:
            raise ValueError('Missing Dependabot directories: ' + ecosystem)
        result.setdefault(ecosystem, set()).update(d.strip('"\'') for d in directories)
    return result


# Manifests deliberately outside Dependabot, with the reason. An entry for a
# file that no longer exists fails, so the list cannot go stale.
UNMONITORED = {
    'pgo/emulated/Dockerfile': 'takes the Alpine release of scripts/build-alpine-packages.sh',
    'pgo/ztpeer/Dockerfile': 'the current Alpine: a test peer, never distributed',
}


def validate_coverage(root, sources):
    files = tracked_files(root)
    stale = sorted(set(UNMONITORED) - set(files))
    if stale:
        raise ValueError('Stale unmonitored entries: ' + ', '.join(stale))
    configured = dependabot_directories((root / '.github/dependabot.yml').read_text())
    manifests = {'package.json': 'npm', 'Cargo.toml': 'cargo', 'Dockerfile': 'docker', 'go.mod': 'gomod', 'pyproject.toml': 'pip',
                 'rust-toolchain.toml': 'rust-toolchain', 'rust-toolchain': 'rust-toolchain'}
    missing = []
    for path in files:
        item = Path(path)
        ecosystem = manifests.get(item.name)
        if item.suffix in ('.csproj', '.fsproj', '.vbproj'):
            ecosystem = 'nuget'
        elif item.match('requirements*.txt'):
            ecosystem = 'pip'
        elif item.name in ('action.yml', 'action.yaml') and path.startswith('.github/actions/'):
            ecosystem = 'github-actions'
        directory = Path('/') / item.parent
        if ecosystem and path not in UNMONITORED and not any(
                directory.match(d) for d in configured.get(ecosystem, ())):
            missing.append(path)
        if item.name in {'Gemfile', 'composer.json', 'pom.xml'}:
            missing.append(path + ' (new ecosystem: add coverage)')
    if '/' not in configured.get('github-actions', set()):
        missing.append('.github/workflows')
    lock, where = {}, {}
    for path in ('platform/sources.lock', *sorted(p.relative_to(root).as_posix() for p in Path(root).glob('soc/*/sources.lock'))):
        for line in (root / path).read_text().splitlines():
            if line.strip() and not line.startswith('#'):
                name = line.split()[0]
                if name in lock:
                    raise ValueError(f'{name}: pinned in {where[name]} and {path}')
                lock[name], where[name] = line.split(), path
    pins = set(lock)
    for source in sources:
        if source.get('lock_entry') == 'linux':
            continue  # Separate kernel publisher.
        policy = source.get('pull_request')
        if bool(policy) == bool(source.get('report_only')):
            raise ValueError('Choose a PR policy or explain report-only monitoring: ' + source['name'])
        if policy and source['kind'] in ('github-channel', 'pypi-channel'):
            if policy['mode'] != 'review' or not policy.get('baseline'):
                raise ValueError('Floating channels need a review baseline: ' + source['name'])
    owners = [s['lock_entry'] for s in sources if 'lock_entry' in s]
    for source in sources:
        for name, repo in source.get('submodules', {}).items():
            owners.append(name)
            if lock.get(name, [])[1:2] != [f'https://github.com/{repo}.git']:
                raise ValueError('Unexpected submodule repository: ' + name)
    missing += [where[n] + ':' + n for n in sorted(pins - set(owners))]
    if len(owners) != len(set(owners)) or set(owners) - pins:
        raise ValueError('Duplicate or stale source-lock coverage')
    if missing:
        raise ValueError('Unmonitored dependency inputs: ' + ', '.join(missing))
    # These monitors use richer companion metadata; don't let it drift from
    # the inputs actually consumed by platform/build.sh.
    metadata = json.loads((root / 'firmware/sources.json').read_text())
    if metadata['json_c']['commit'] != lock['json-c'][2]:
        raise ValueError('json-c metadata disagrees with platform source pin')


GHOSTTY_NEXT = r'(\d+\.\d+\.\d+)-next\.(\d+)\.g[0-9a-f]+'


def npm_sources(root):
    result = []
    for path in tracked_files(root):
        if Path(path).name != 'package.json':
            continue
        manifest = json.loads((root / path).read_text())
        for name, value in {**manifest.get('dependencies', {}), **manifest.get('devDependencies', {})}.items():
            actual, pin = name, value
            if value.startswith('npm:'):
                actual, pin = value[4:].rsplit('@', 1)
            # Current manifests pin exact versions. A range needs a deliberate
            # lockfile-aware implementation instead of silently skipping it.
            preview = actual == 'ghostty-web' and re.fullmatch(GHOSTTY_NEXT, pin)
            if not preview and not re.fullmatch(r'\d+\.\d+\.\d+', pin):
                raise ValueError('Unsupported npm pin in ' + path + ': ' + name + '=' + value)
            pattern = r'"' + re.escape(name) + r'"\s*:\s*"' + re.escape(value[:-len(pin)]) + r'(' + re.escape(pin) + r')"'
            source = dict(name='npm: ' + name, path=path, pattern=pattern, kind='npm', package=actual)
            if name == '@types/node':
                source['policy'] = 'New majors are reported here, but Dependabot keeps types aligned with Node 26'
            result.append(source)
    return result
