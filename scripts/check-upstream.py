#!/usr/bin/env python3
"""Report upstream changes without rewriting qualified source pins or executing downloads."""
import argparse
import chips
from dependency_coverage import GHOSTTY_NEXT, validate_coverage, npm_sources
from concurrent.futures import ThreadPoolExecutor
import html
import io
import json
import os
from pathlib import Path
import re
import tarfile
import urllib.parse
import urllib.request

ROOT = Path(__file__).resolve().parents[1]


class SameHostRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        # The GitHub API redirects a renamed repository to its numeric address on the same host.
        # Never forward a token to a different host.
        old, new = urllib.parse.urlparse(req.full_url), urllib.parse.urlparse(newurl)
        if (new.scheme, new.netloc) != ('https', old.netloc):
            return None
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def request_bytes(url, limit=4 * 1024 * 1024):
    if urllib.parse.urlparse(url).scheme != 'https':
        raise ValueError('Only HTTPS sources are supported')
    headers = {'User-Agent': 'NanoKVM-OS-upstream-watch'}
    if urllib.parse.urlparse(url).netloc == 'api.github.com':
        headers['Accept'] = 'application/vnd.github+json'
        if os.environ.get('GH_TOKEN'):
            headers['Authorization'] = 'Bearer ' + os.environ['GH_TOKEN']
    req = urllib.request.Request(url, headers=headers)
    with urllib.request.build_opener(SameHostRedirect).open(req, timeout=25) as response:
        raw = response.read(limit + 1)
    if len(raw) > limit:
        raise ValueError(f'Source response exceeds {limit} bytes')
    return raw


def request(url):
    return request_bytes(url).decode('utf-8')


def github(path):
    return json.loads(request('https://api.github.com/' + path))


def github_tags(repo):
    tags = []
    for page in range(1, 21):
        batch = github('repos/' + repo + '/tags?per_page=100&page=' + str(page))
        tags.extend(batch)
        if len(batch) < 100:
            return tags
    raise ValueError('Tag pagination exceeded 2000 entries; refusing an incomplete latest-version check')


def docker_tags(repo):
    tags = []
    for page in range(1, 21):
        url = f'https://hub.docker.com/v2/repositories/{repo}/tags?page_size=100&page={page}'
        batch = json.loads(request(url))
        tags.extend(item['name'] for item in batch['results'])
        if not batch['next']:
            return tags
    raise ValueError('Docker tag pagination exceeded 2000 entries')


def version(value, separator='.'):
    value = value.replace(separator, '.')
    if not re.fullmatch(r'\d+(?:\.\d+)*', value):
        raise ValueError('Not a stable numeric version: ' + value)
    parts = tuple(int(x) for x in value.split('.'))
    return parts + (0,) * max(0, 4 - len(parts))


def rustdesk_release_reference():
    """Resolve the stable release first, then its gitlink at an immutable commit."""
    repo = 'rustdesk/rustdesk'
    release = github('repos/' + repo + '/releases/latest')
    tag = release['tag_name']
    if release.get('draft') or release.get('prerelease') or not re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+', tag):
        raise ValueError('Expected a published stable RustDesk release')
    commit = github('repos/' + repo + '/commits/' + tag)['sha']
    if not re.fullmatch(r'[0-9a-f]{40}', commit):
        raise ValueError('Invalid RustDesk release commit')
    submodule = github('repos/' + repo + '/contents/libs/hbb_common?ref=' + commit)
    # GitHub Contents API also labels submodules as "file" on older API versions.
    if (submodule.get('type') not in ('submodule', 'file')
            or submodule.get('submodule_git_url') != 'https://github.com/rustdesk/hbb_common'
            or not re.fullmatch(r'[0-9a-f]{40}', submodule.get('sha', ''))):
        raise ValueError('Expected the hbb_common submodule pinned by the RustDesk release')
    return dict(rustdesk_version=tag, rustdesk_commit=commit, hbb_common_commit=submodule['sha'])


def select_sources(sources, cadence='all'):
    """Filter before network requests; manual checks default to all cadences."""
    if cadence not in ('all', 'daily', 'quarterly'):
        raise ValueError('Unknown check cadence: ' + cadence)
    for source in sources:
        if source.get('cadence', 'daily') not in ('daily', 'quarterly'):
            raise ValueError('Unknown source cadence: ' + source['name'])
    return [s for s in sources if cadence == 'all' or s.get('cadence', 'daily') == cadence]


def current_pin(root, source):
    path = (root / source['path']).resolve()
    if not path.is_relative_to(root.resolve()):
        raise ValueError('Source path escapes repository')
    matches = re.findall(source['pattern'], path.read_text(), re.MULTILINE)
    if len(matches) != 1 or not isinstance(matches[0], str):
        raise ValueError('Expected exactly one source pin in ' + source['path'])
    return matches[0]


def alpine_index(raw, arch, packages=None):
    # Metadata only: no extraction and no execution of package code.
    with tarfile.open(fileobj=io.BytesIO(raw), mode='r:gz') as archive:
        members = [m for m in archive.getmembers() if m.name == 'APKINDEX']
        if len(members) != 1 or not members[0].isfile() or members[0].size > 32 * 1024 * 1024:
            raise ValueError('Invalid or oversized APKINDEX')
        text = archive.extractfile(members[0]).read().decode('utf-8')
    found = {}
    for record in text.strip().split('\n\n'):
        fields = dict(line.split(':', 1) for line in record.splitlines() if ':' in line)
        name = fields.get('P')
        # Multiple SDKs can ship different versions of the same completion
        # package. Only require an unambiguous version for monitored names.
        if name and packages is not None and name not in packages:
            continue
        if not name or name in found or fields.get('A') not in (arch, 'noarch'):
            raise ValueError('Duplicate package or unexpected architecture: ' + str(name))
        found[name] = fields['V']
    return found


def alpine_packages(branch, arch, packages, path, prefix):
    available = {}
    for channel in ('v' + branch + '/main', 'v' + branch + '/community'):
        url = 'https://dl-cdn.alpinelinux.org/alpine/' + channel + '/' + arch + '/APKINDEX.tar.gz'
        for name, v in alpine_index(request_bytes(url), arch, packages).items():
            available.setdefault(name, (v, url))
    return [dict(name=prefix + name, path=path, current=f'Alpine {branch} {arch}',
                 latest=available.get(name, ('?', ''))[0], link=available.get(name, ('?', ''))[1],
                 status='repository-managed' if name in available else 'error',
                 detail='Available package; installed versions are not inspected' if name in available else 'Required package absent from configured channels')
            for name in sorted(packages)]


def recipe_dependencies(root, path):
    """The Alpine packages that the recipes below path name."""
    packages = set()
    for recipe in (root / path).glob('*/APKBUILD'):
        for assignment in re.findall(r'^(?:make)?depends=(.*)$', recipe.read_text(), re.M):
            if not re.fullmatch(r'"[^"\n]*"', assignment):
                raise ValueError('Unsupported APK dependency expression in ' + str(recipe.relative_to(root)))
            for item in assignment[1:-1].split():
                # The list so far, and what soc/<chip>/chip.toml adds to it (chip_depends).
                if item in ('$depends', '${CHIP_BASE_DEPENDS:?}'):
                    continue
                if item.startswith(('!', 'nanokvm-')):
                    continue
                name = re.split(r'[<>=~]', item)[0]
                if name == 'nanokvm':
                    continue
                if not re.fullmatch(r'[a-zA-Z0-9+_.-]+', name):
                    raise ValueError('Unrecognized APK dependency: ' + item)
                packages.add(name)
    return packages


def chip_depends(chip):
    """The Alpine packages that only this chip's nanokvm-base and nanokvm-release require; a variable names one of our own
    packages."""
    return {re.split(r'[<>=~]', item)[0] for item in (chip.base_depends + ' ' + chip.release_depends).split()
            if not item.startswith(('!', 'nanokvm'))}


def chip_alpine_inputs(root, chip):
    """The packages that the build of a chip takes from Alpine itself: soc/<chip>/alpine.sh and its own recipes."""
    name, arch = re.escape(chip.facts.minirootfs), chip.arch
    branch = current_pin(root, dict(path='platform/sources.lock', pattern=(
        rf'^{name}\s+\S*/alpine/v([0-9]+\.[0-9]+)/releases/{arch}/'
        rf'alpine-minirootfs-\1\.[0-9]+-{arch}\.tar\.gz\s')))
    text = (root / 'soc' / chip.name / 'alpine.sh').read_text()
    groups = re.findall(r'^(\w+)_packages=\(([^()]*)\)$', text, re.M)
    names = [group for group, _ in groups]
    if not names or len(set(names)) != len(names) or not set(chip.alpine_groups).issubset(names):
        raise ValueError(f'{chip.name}: check the package lists in alpine.sh, expected {chip.alpine_groups}')
    packages = {'busybox', 'apk-tools'} | chip_depends(chip)
    if (root / 'soc' / chip.name / 'packages').is_dir():
        packages |= recipe_dependencies(root, f'soc/{chip.name}/packages')
    for group, names in groups:
        if not names.split() or not all(re.fullmatch(r'[a-zA-Z0-9+_.-]+', n) for n in names.split()):
            raise ValueError('Invalid package list: ' + group)
        packages.update(names.split())
    return branch, packages


def check_chip_alpine_inventories(root=ROOT):
    rows = []
    for chip in chips.chips(root).values():
        path = f'soc/{chip.name}/alpine.sh'
        if not chip.alpine_groups and not (root / path).is_file():
            continue
        try:
            branch, packages = chip_alpine_inputs(root, chip)
            rows += alpine_packages(branch, chip.arch, packages, path, f'Alpine {chip.name}: ')
        except Exception as error:
            rows.append(dict(name=f'Alpine package inventory of {chip.name}', path=path, current='?', latest='?',
                             link='', status='error', detail=str(error)))
    return rows


SHARED_RECIPES = 'firmware/alpine/packages'


def shared_alpine_inputs(root):
    """The packages that the shared recipes, those of the first chip and the VPN extensions take from Alpine."""
    branch = current_pin(root, dict(path='scripts/build-alpine-packages.sh', pattern=r'ALPINE_VERSION="([0-9.]+)"'))
    packages = recipe_dependencies(root, SHARED_RECIPES) | chip_depends(chips.chips(root)[chips.FIRST])
    # Optional VPN packages use the same repository resolver as Software.
    tools = (root / 'server-cpp/src/extensions/vpn.cpp').read_text()
    match = re.search(r'std::map<std::string, std::string> tools\{(.+?)\};', tools, re.S)
    if not match:
        raise ValueError('VPN package inventory could not be read')
    optional = set(re.findall(r'\{"([^"\n]+)",', match[1]))
    # ZeroTier is shipped as nanokvm-zerotier and tracked in upstream-watch.json.
    optional.discard('zerotier')
    optional = {'wireguard-tools' if name == 'wireguard' else name for name in optional}
    return branch, packages | optional | {'busybox', 'apk-tools'}


def check_alpine_inventory(root=ROOT):
    try:
        branch, packages = shared_alpine_inputs(root)
        return alpine_packages(branch, 'riscv64', packages, SHARED_RECIPES, 'Alpine: ')
    except Exception as error:
        return [dict(name='Alpine package inventory', path=SHARED_RECIPES, current='?', latest='?', link='',
                     status='error', detail=str(error))]


def ghostty_target(current, tags):
    # The next channel is numbered after the *previous* stable release.
    # A new stable takes precedence. Never propose returning to that old base.
    pin = re.fullmatch(GHOSTTY_NEXT, current)
    if version(tags['latest']) > version(pin[1]):
        return tags['latest'], 'update available'
    candidate = re.fullmatch(GHOSTTY_NEXT, tags['next'])
    if not candidate:
        raise ValueError('Unexpected ghostty-web next tag: ' + tags['next'])
    if current == tags['next']:
        return current, 'current'
    a, b = [(version(match[1]), int(match[2])) for match in (pin, candidate)]
    return tags['next'], 'update available' if b > a else ('pinned ahead' if a > b else 'divergent')


def check(source, root=ROOT):
    result = dict(name=source['name'], path=source['path'], current='?', latest='?', status='error', link='')
    try:
        current = current_pin(root, source)
        result['current'] = current
        kind = source['kind']
        if kind == 'npm' and source['package'] == 'ghostty-web' and re.fullmatch(GHOSTTY_NEXT, current):
            tags = json.loads(request('https://registry.npmjs.org/-/package/ghostty-web/dist-tags'))
            latest, status = ghostty_target(current, tags)
            result.update(latest=latest, status=status, link='https://www.npmjs.com/package/ghostty-web',
                          detail='Tracking next until a newer stable release. Dependabot opens a separate PR.')
        elif kind == 'npm':
            data = json.loads(request('https://registry.npmjs.org/' + urllib.parse.quote(source['package'], safe='') + '/latest'))
            latest = data['version']
            result.update(latest=latest, link='https://www.npmjs.com/package/' + source['package'])
            a, b = version(current), version(latest)
            result['status'] = 'update available' if b > a else ('current' if a == b else 'pinned ahead')
            if source.get('policy'):
                result['detail'] = source['policy']
        elif kind == 'pypi-channel':
            package, _, upper = current.partition('<')
            url = 'https://pypi.org/pypi/' + urllib.parse.quote(package, safe='') + '/json'
            data = json.loads(request_bytes(url, limit=16 * 1024 * 1024))
            stable = [v for v, files in data['releases'].items()
                      if re.fullmatch(r'[0-9]+(?:\.[0-9]+)*', v) and any(not f['yanked'] for f in files)]
            eligible = [v for v in stable if not upper or version(v) < version(upper)]
            result.update(latest=max(eligible, key=version), link=data['info']['package_url'],
                          status='repository-managed', detail='Latest stable release: ' + max(stable, key=version))
        elif kind == 'github-channel':
            data = github('repos/' + current + '/releases/latest')
            assets = {a['name'] for a in data['assets']}
            missing = set(source.get('assets', ())) - assets
            if missing:
                raise ValueError('Latest release is missing: ' + ', '.join(sorted(missing)))
            result.update(current='latest release channel', latest=data['tag_name'], link=data['html_url'],
                          status='repository-managed', detail='Resolved when building or installing this component')
        elif kind == 'rustdesk-release-reference':
            reference = rustdesk_release_reference()
            pinned = json.loads((root / source['path']).read_text())
            latest = reference['rustdesk_version']
            a, b = version(current), version(latest)
            same = all(pinned.get(key) == value for key, value in reference.items())
            status = ('update available' if b > a else 'pinned ahead' if a > b else
                      'current' if same else 'review upstream replacement')
            result.update(latest=latest, status=status,
                          link='https://github.com/rustdesk/rustdesk/releases/tag/' + latest,
                          reference=reference, candidate_key=':'.join(reference.values()),
                          detail='Review RustDesk and its bundled hbb_common together. '
                                 'These are protocol references, not linked build dependencies; '
                                 'port and test protocol changes before updating upstream.json. '
                                 'RustDesk commit: ' + reference['rustdesk_commit'] +
                                 '; hbb_common commit: ' + reference['hbb_common_commit'])
        elif kind == 'github-release-commit':
            release = github('repos/' + source['repo'] + '/releases/latest')
            if release.get('draft') or release.get('prerelease'):
                raise ValueError('Expected a published stable release')
            head = github('repos/' + source['repo'] + '/commits/' + urllib.parse.quote(release['tag_name'], safe=''))['sha']
            data = github('repos/' + source['repo'] + '/compare/' + current + '...' + head)
            result.update(upstream_commit=head, latest=release['tag_name'] + ' (' + head[:12] + ')', link=release['html_url'],
                          status={'ahead': 'update available', 'identical': 'current',
                                  'behind': 'pinned ahead', 'diverged': 'review branch divergence'}[data['status']])
        elif kind == 'alpine-rootfs':
            branch = '.'.join(current.split('.')[:2])
            arch = source.get('arch', 'riscv64')
            url = 'https://dl-cdn.alpinelinux.org/alpine/v' + branch + '/releases/' + arch + '/'
            values = re.findall(r'alpine-minirootfs-([0-9]+\.[0-9]+\.[0-9]+)-' + re.escape(arch), request(url))
            latest = max(values, key=version)
            result.update(latest=latest, link=url, status='update available' if version(latest) > version(current) else ('current' if latest == current else 'pinned ahead'))
        elif kind == 'github-reference':
            repo = source['repo']
            branch = github('repos/' + repo)['default_branch']
            base = github('repos/' + repo + '/commits/' + current)['sha']
            head = github('repos/' + repo + '/commits/' + urllib.parse.quote(branch, safe=''))['sha']
            result.update(latest=head, link='https://github.com/' + repo,
                          status='current' if base == head else 'review upstream replacement', detail=source['detail'])
        elif kind == 'github-commit':
            repo = source['repo']
            branch = source.get('branch') or github('repos/' + repo)['default_branch']
            endpoint = 'repos/' + repo + '/compare/' + current + '...' + urllib.parse.quote(branch, safe='')
            head = github('repos/' + repo + '/commits/' + urllib.parse.quote(branch, safe=''))['sha']
            data = github(endpoint.rsplit('...', 1)[0] + '...' + head)
            result.update(latest=head,
                          link=data['html_url'])
            result['status'] = {'ahead': 'upstream changes', 'identical': 'current',
                                'behind': 'pinned ahead', 'diverged': 'review branch divergence'}[data['status']]
        elif kind in ('github-tags', 'docker-tags', 'dotnet-lts', 'index'):
            if kind == 'dotnet-lts':
                channels = json.loads(request(source['url']))['releases-index']
                candidates = [r['channel-version'] for r in channels
                              if r['release-type'] == 'lts' and r['support-phase'] in ('active', 'maintenance')]
                result['link'] = source['url']
            elif kind == 'github-tags':
                repo = source['repo']
                tags = github_tags(repo)
                text = '\n'.join(item['name'] for item in tags)
                result['link'] = 'https://github.com/' + repo + '/tags'
            elif kind == 'docker-tags':
                text = '\n'.join(docker_tags(source['repo']))
                result['link'] = 'https://hub.docker.com/r/' + source['repo'] + '/tags'
            else:
                text = request(source['url'])
                result['link'] = source['url']
            if kind != 'dotnet-lts':
                candidates = re.findall(source['upstream_pattern'], text, re.MULTILINE)
            if not candidates:
                raise ValueError('No stable upstream versions found')
            sep = source.get('separator', '.')
            if source.get('same_major'):
                candidates = [x for x in candidates if version(x, sep)[0] == version(current, sep)[0]]
                if not candidates:
                    raise ValueError('No stable versions in selected major')
                result['detail'] = 'Selected major only; changing the runtime major requires an explicit migration'
            latest = max(candidates, key=lambda x: version(x, sep))
            result['latest'] = latest
            a, b = version(current, sep), version(latest, sep)
            result['status'] = 'update available' if b > a else ('current' if a == b else 'pinned ahead')
        else:
            raise ValueError('Unknown source kind: ' + kind)
    except Exception as error:
        # Keep per-source failures visible without hiding successfully checked sources.
        result['detail'] = str(error)
    return result


def render(results):
    def cell(value):
        return html.escape(str(value)).replace('|', '&#124;').replace('\n', ' ')
    lines = ['# Upstream dependency updates', '',
             'Coverage audit for the selected cadence (tinyalsa and Arm Optimized Routines: quarterly; other sources: daily): Dependabot handles manifest PRs; this report independently checks direct npm versions, native pins, patched references and Alpine package availability. Latest releases are shown even during Dependabot cooldown.', '',
             '| Component | Pinned | Upstream | Result | Pin file |',
             '|---|---|---|---|---|']
    for item in results:
        upstream = cell(item['latest'])
        if item['link']:
            upstream = '[' + upstream + '](' + item['link'] + ')'
        status = item['status']
        if item.get('detail'):
            status += ': ' + item['detail']
        lines.append('| ' + ' | '.join([cell(item['name']), cell(item['current']), upstream,
                                        cell(status), cell(item['path'])]) + ' |')
    lines += ['', '## Integration requirements', '',
              '- Review upstream changes and preserve NanoKVM patches; a newer commit on a vendor branch is a review candidate, not a qualified release.',
              '- Update related source/archive hashes, module ABI and platform output manifest together after rebuilding and testing.',
              '- Selected Buildroot packages and compiler/libc recipes follow the stable Buildroot release pin. Development-branch recipe changes do not produce reports or PRs; GCC stable releases are checked separately.',
              '- Production OpenSSL follows the pinned 3.5 LTS source branch. Other Alpine repository-managed rows show availability, not the installed device version.',
              '- This watcher does not run apk upgrade or change devices.',
              '- Retired Buildroot OpenVPN 3/Asio, Superfile, private apk-tools and vendor-libc loader recipes are excluded; they do not describe the current Alpine package set.',
              '- Alpine branch monitoring does not update installed APKs. APK package revisions and firmware release approval remain separate.',
              '- OpenSBI releases are monitored separately. Opaque base-FIP/vendor blobs follow the SDK source pin; local patches and historical experiments require manual qualification.',
              '- GitHub tags are paginated; exceeding the bounded scan fails visibly. Pinned-ahead and divergent results require review; they never trigger a downgrade.',
              '- Errors mean an upstream check was incomplete, not that the component is current.', '']
    return '\n'.join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--inventory', action='store_true', help='Validate and list local pins without network access')
    parser.add_argument('--output', type=Path, help='Write Markdown report')
    parser.add_argument('--cadence', choices=('all', 'daily', 'quarterly'), default='all')
    args = parser.parse_args()
    sources = json.loads((ROOT / '.github/upstream-watch.json').read_text())['sources']
    validate_coverage(ROOT, sources)
    sources += npm_sources(ROOT)
    if len({source['name'] for source in sources}) != len(sources):
        raise ValueError('Duplicate source name')
    if args.inventory:
        branch, packages = shared_alpine_inputs(ROOT)
        for package in sorted(packages):
            print('Alpine:', package, branch, SHARED_RECIPES)
        for chip in chips.chips(ROOT).values():
            path = f'soc/{chip.name}/alpine.sh'
            if chip.alpine_groups or (ROOT / path).is_file():
                branch, packages = chip_alpine_inputs(ROOT, chip)
                for package in sorted(packages):
                    print(f'Alpine {chip.name}:', package, branch, path)
        for source in sources:
            print(source['name'], current_pin(ROOT, source), source['path'])
            for name in source.get('submodules', {}):
                print(name, 'via', source['name'], source['path'])
        return
    sources = select_sources(sources, args.cadence)
    with ThreadPoolExecutor(max_workers=4) as workers:
        results = list(workers.map(check, sources))
    if args.cadence != 'quarterly':
        results += check_alpine_inventory()
        results += check_chip_alpine_inventories()
    body = render(results)
    if args.output:
        args.output.write_text(body)
    if os.environ.get('GITHUB_STEP_SUMMARY'):
        Path(os.environ['GITHUB_STEP_SUMMARY']).write_text(body)
    print(body)
    if any(x['status'] == 'error' for x in results):
        raise SystemExit('One or more upstream checks failed; see the report')


if __name__ == '__main__':
    main()
