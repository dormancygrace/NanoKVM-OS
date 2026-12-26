#!/usr/bin/env python3
"""Durable Pages package snapshots; Actions artifacts are transport, not storage.

The catalog and its hash-checked objects are carried into every deployment.
Public OS releases activate their signed candidates. Package-only OS updates and
add-ons activate independently.
"""
import argparse
from datetime import datetime, timezone
from html import escape
import hashlib
import importlib.util
import io
import json
import os
from pathlib import Path
import re
import shutil
import stat
import tempfile
import urllib.error
import zipfile
import uuid

import addon_packages
import chips
from release_assets import LEGACY_MAJOR, REQUIRED, TECHNICAL, is_current

_spec = importlib.util.spec_from_file_location('assembler', Path(__file__).with_name('assemble-apk-repo.py'))
a = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(a)
BASE = a.PAGES_URL
CATALOG = 'package-store/catalog.json'
LIMIT = 950_000_000  # Leave headroom below the published Pages 1 GB limit.
WORKFLOWS = {'release.yml': 'os', 'rustdesk.yml': 'addon', 'addon.yml': 'addon', 'zerotier.yml': 'addon', 'zeroclaw.yml': 'addon'}
BRIDGE = 'v4.3.2'
# Existing catalogs and releases predate the Alpine branch field.
LEGACY_ALPINE = '3.24'
# Where the add-ons of a chip are served. The later entries are copies for
# installed versions that read an older address, whatever their Alpine branch.
ADDON_FEEDS = {chip.feed: chip.addon_feeds for chip in chips.chips().values()}
# The original stable URL stops at the bridge. Only its updater can opt in to v5 and later.
OS_FEEDS = ('', 'legacy', 'stable', 'beta')
SAFE = re.compile(r'[A-Za-z0-9][A-Za-z0-9+_.-]*')


def filename(name):
    if not isinstance(name, str) or not SAFE.fullmatch(name):
        raise ValueError(f'Unsafe filename: {name!r}')
    return name


def arch_of(item):
    # Schema 1 predates Pro. Keep existing object keys and artifact names intact.
    return addon_packages.architecture(item.get('arch', 'riscv64'))


def os_artifact(tag, arch):
    addon_packages.architecture(arch)
    return 'pages-candidate-os-' + ('' if arch == 'riscv64' else arch + '-') + tag


def check_addon_artifact(name, meta):
    # SG2002 producers use both matrix names and full version tags.
    feed = arch_of(meta)
    if feed != 'riscv64':
        if name != f'pages-candidate-{feed}-' + meta['tag']:
            raise ValueError('Candidate name differs from the add-on version of its chip')
    elif other := next((f for f in ADDON_FEEDS if f != feed and name.startswith(f'pages-candidate-{f}-')), None):
        raise ValueError(f'Add-on candidate requires {other} metadata')


def identity(kind, tag, arch='riscv64'):
    addon_packages.architecture(arch)
    if kind not in ('os', 'addon') or not (a.VERSION if kind == 'os' else addon_packages.TAG).fullmatch(tag):
        raise ValueError(f'Invalid snapshot: {kind}/{tag}')
    return kind + '/' + ('' if arch == 'riscv64' else arch + '/') + tag


def version(item):
    if item['kind'] == 'os':
        return a.order({'tag_name': item['tag'], 'published_at': ''})
    m = addon_packages.TAG.fullmatch(item['tag'])
    return tuple(map(int, m[2].split('.'))), int(m[3])


def feed_releases(published, feed):
    """Newest first. The stable feed stays absent until first use."""
    releases = sorted(published, key=a.order, reverse=True)
    if not feed:
        return [r for r in releases if r['tag_name'].startswith('v4.') and not a.is_beta(r)
                and a.order(r) <= a.order({'tag_name': BRIDGE})]
    if feed == 'beta':
        # Never mirror Stable. Drop the prerelease once its final version ships.
        current = next((r for r in releases if is_current(r['tag_name'])), None)
        return [current] if current and a.is_beta(current) else []
    if feed == 'legacy':
        return [r for r in releases if r['tag_name'].startswith('v4.') and not a.is_beta(r)]
    return [r for r in releases if is_current(r['tag_name']) and not a.is_beta(r)]


def release_branch(metadata):
    branch = metadata.get('alpine_branch', LEGACY_ALPINE)
    if not isinstance(branch, str) or not re.fullmatch(r'[0-9]+[.][0-9]+', branch):
        raise ValueError(f'Invalid Alpine branch: {branch!r}')
    return branch


def retained(snapshots, published):
    """Keep the stable heads of 4.x and of the later line per Alpine branch, the bridge and current add-ons."""
    groups, result = {}, {}
    # Companion builds can arrive later. Only a snapshot for the same
    # architecture can supersede its beta and the APKs needed for the next delta.
    for arch in addon_packages.ARCHES:
        available = ({'tag_name': i['tag']} for i in snapshots.values()
                     if i['kind'] == 'os' and i['tag'] in published and arch_of(i) == arch)
        for release in feed_releases(available, 'beta'):
            key = identity('os', release['tag_name'], arch)
            result[key] = snapshots[key]
    for item in snapshots.values():
        if item['kind'] == 'addon':
            group = (arch_of(item), addon_packages.TAG.fullmatch(item['tag'])[1])
        else:
            tag = item['tag']
            m = a.VERSION.fullmatch(tag)
            if tag not in published or int(m[1]) < LEGACY_MAJOR or m[4]:
                continue
            # Stable serves one head per Alpine branch, whatever its major.
            group = (arch_of(item), is_current(tag), release_branch(item))
            if tag == BRIDGE:
                result[identity('os', tag, arch_of(item))] = item
        if group not in groups or version(item) > version(groups[group]):
            groups[group] = item
    for item in groups.values():
        result[identity(item['kind'], item['tag'], arch_of(item))] = item
    return result


def inventory():
    result, page = [], 1
    while True:
        batch = json.loads(a.fetch(f'https://api.github.com/repos/{a.REPOSITORY}/releases?per_page=100&page={page}', 'application/vnd.github+json'))
        result.extend(batch)
        if len(batch) < 100:
            return result
        page += 1


class Store:
    def __init__(self, cache):
        self.cache = Path(cache)
        self.cache.mkdir(parents=True, exist_ok=True)
        self.snapshots, self.seen = {}, set()
        self.winget = {}
        # Object path -> the feed file that holds the same bytes, deployed
        # instead of a second copy under package-store/objects.
        self.served = {}

    def put(self, name, data, path=None):
        filename(name)
        sha = hashlib.sha256(data).hexdigest()
        path = path or f'package-store/objects/{sha}/{name}'
        target = self.cache / path
        target.parent.mkdir(parents=True, exist_ok=True)
        if target.exists() and target.read_bytes() != data:
            raise ValueError(f'Immutable object changed: {path}')
        target.write_bytes(data)
        return {'path': path, 'sha256': sha, 'size': len(data)}

    def get(self, item):
        path, sha, size = item['path'], item['sha256'], item['size']
        if (not re.fullmatch(r'[a-f0-9]{64}', sha) or type(size) is not int or not 0 < size <= LIMIT
                or not re.fullmatch(r'package-store/objects/[a-f0-9]{64}/[A-Za-z0-9][A-Za-z0-9+_.-]*', path)):
            raise ValueError('Invalid catalog object')
        target = self.cache / path
        url = BASE + '/' + path
        if path in self.served:
            feed = self.served[path]
            if (not re.fullmatch(r'(?:(?:(?:beta|legacy|stable|testing)/)?alpine/v[0-9.]+|addons(?:/v[0-9.]+)?)/(?:' + '|'.join(ADDON_FEEDS) + r')/[A-Za-z0-9][A-Za-z0-9+_.-]*[.]apk', feed)
                    or feed.rsplit('/', 1)[1] != path.rsplit('/', 1)[1]):
                raise ValueError('Invalid catalog feed path')
            # Feed names are not content addresses: key the cached copy by hash.
            url = BASE + '/' + feed + '?sha256=' + sha
        data = target.read_bytes() if target.exists() else a.fetch(url)
        if len(data) != size or hashlib.sha256(data).hexdigest() != sha:
            raise ValueError(f'Corrupt Pages object: {path}')
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
        return data

    def load(self):
        data = read_catalog()
        if data['schema'] != 1:
            raise ValueError('Unsupported Pages catalog schema')
        for key, item in data['snapshots'].items():
            if identity(item['kind'], item['tag'], arch_of(item)) != key:
                raise ValueError('Invalid snapshot key')
            for name in item['files']:
                filename(name)
            if item['kind'] == 'os':
                release_branch(item)
            packages_release(item)
        self.winget = data.get('winget', {})
        self.snapshots = data['snapshots']
        self.served = data.get('served', {})
        self.seen = set(data['artifacts'])

    def add(self, kind, tag, files, commit, published_at=None, alpine_branch=LEGACY_ALPINE, arch='riscv64'):
        key = identity(kind, tag, arch)
        commit_sha(commit)
        item = {'kind': kind, 'tag': tag, 'files': files, 'commit': commit}
        if arch != 'riscv64':
            if kind == 'os' and (not is_current(tag) or alpine_branch != '3.25'):
                raise ValueError('Pro requires a release after 4.x on Alpine 3.25')
            item['arch'] = arch
        if alpine_branch != LEGACY_ALPINE:
            item['alpine_branch'] = alpine_branch
        if published_at is not None:
            item.update(packages_only=True, published_at=published_at)
            packages_release(item)
        if key in self.snapshots and self.snapshots[key] != item:
            raise ValueError(f'Refusing to replace immutable snapshot {key}')
        self.snapshots[key] = item

    def candidate(self, data, expected_kind, expected_commit=None):
        # Never extract an untrusted ZIP onto the host filesystem.
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            names = z.namelist()
            if len(names) != len(set(names)) or sum(i.file_size for i in z.infolist()) > LIMIT:
                raise ValueError('Duplicate entries or oversized candidate')
            for entry in z.infolist():
                filename(entry.filename)
                mode = entry.external_attr >> 16
                if entry.is_dir() or (stat.S_IFMT(mode) and not stat.S_ISREG(mode)):
                    raise ValueError('Candidate contains a non-regular file')
            meta = snapshot_meta(z)
            kind, tag = meta['kind'], meta['tag']
            arch = arch_of(meta)
            identity(kind, tag, arch)
            if expected_commit is not None and meta['commit'] != expected_commit:
                raise ValueError('Candidate commit differs from its producer run')
            if kind != expected_kind:
                raise ValueError('Candidate kind differs from its producer workflow')
            sums = a.checksums(z.read('SHA256SUMS').decode())
            if set(sums) != set(names) - {'snapshot.json', 'SHA256SUMS'}:
                raise ValueError('Incomplete candidate checksums')
            files = {}
            for name in sorted(sums):
                payload = z.read(name)
                if hashlib.sha256(payload).hexdigest() != sums[name]:
                    raise ValueError(f'Candidate checksum mismatch: {name}')
                if kind == 'os':
                    source = meta.get('packages_only') and name == source_name(tag)
                    if name not in TECHNICAL and not name.endswith('.apk') and not source:
                        raise ValueError('Unexpected OS file')
                elif name != tag + '.apk':
                    raise ValueError('Unexpected add-on file')
                files[name] = self.put(name, payload)
            branch = LEGACY_ALPINE
            if kind == 'os':
                if not REQUIRED <= files.keys():
                    raise ValueError('Incomplete OS metadata')
                manifest = json.loads(self.get(files['packages.json']))
                branch = release_branch(manifest)
                if manifest.get('arch', arch) != arch:
                    raise ValueError('Wrong OS manifest architecture')
                if manifest['release'] != tag[1:].replace('-beta', '_beta').replace('_beta.', '_beta'):
                    raise ValueError('Wrong OS manifest version')
                # Unchanged packages may originate many releases earlier. Keep
                # the complete dependency closure, not just changed APKs.
                available = {(n, f['sha256']): f for s in self.snapshots.values()
                             if s['kind'] == 'os' and arch_of(s) == arch for n, f in s['files'].items()}
                for name, size in a.index_packages(self.get(files['APKINDEX.tar.gz'])).items():
                    filename(name)
                    record = next(p for p in manifest['packages'].values() if p['apk'] == name)
                    if name not in files:
                        files[name] = available[name, record['apk_sha256']]
                    if files[name]['size'] != size or files[name]['sha256'] != record['apk_sha256']:
                        raise ValueError(f'Incorrect OS package closure: {name}')
            elif tag + '.apk' not in files:
                raise ValueError('Missing add-on APK')
            self.add(kind, tag, files, meta['commit'], meta.get('published_at'), branch, arch)

    def ingest(self, public):
        # Scan ALL pending production artifacts. GitHub concurrency replaces
        # pending runs, so consuming only the triggering run loses publications.
        # A draft's public downloads and its matching package candidate stay in
        # GitHub until the maintainer publishes it. Pages has no private paths.
        # A packages-only update instead has an immutable tag reserved first.
        refs = json.loads(a.fetch(f'https://api.github.com/repos/{a.REPOSITORY}/git/matching-refs/tags/v',
                                  'application/vnd.github+json'))
        tagged = {r['ref'].removeprefix('refs/tags/') for r in refs}
        # Older publishers staged private drafts in the catalog and recorded
        # their artifact IDs. Recover an activated head even if already seen.
        missing = {items[0]['tag_name'] for feed in OS_FEEDS
                   if (items := feed_releases(public.values(), feed))
                   and 'os/' + items[0]['tag_name'] not in self.snapshots}
        pending, page = [], 1
        while True:
            url = f'https://api.github.com/repos/{a.REPOSITORY}/actions/artifacts?per_page=100&page={page}'
            batch = json.loads(a.fetch(url, 'application/vnd.github+json'))['artifacts']
            for artifact in batch:
                name = artifact['name']
                if artifact['expired'] or not name.startswith('pages-candidate-'):
                    continue
                tag = name.removeprefix('pages-candidate-os-')
                for feed in ADDON_FEEDS:
                    tag = tag.removeprefix(feed + '-')
                if tag != name and tag not in tagged:
                    continue
                if artifact['id'] not in self.seen or tag in missing:
                    pending.append(artifact)
            if len(batch) < 100:
                break
            page += 1
        runs = {}
        for artifact in sorted(pending, key=lambda x: x['id']):
            run_id = artifact['workflow_run']['id']
            if run_id not in runs:
                runs[run_id] = json.loads(a.fetch(f'https://api.github.com/repos/{a.REPOSITORY}/actions/runs/{run_id}', 'application/vnd.github+json'))
            run = runs[run_id]
            workflow = run['path'].removeprefix('.github/workflows/')
            # The production-only upload step is the authorization;
            # PR/dry-run build artifacts have different names and are not read.
            if not trusted_run(run):
                print(f'Ignoring non-production artifact {artifact["id"]} from run {run_id}')
                self.seen.add(artifact['id'])
                continue
            if run['status'] != 'completed':
                continue  # Its workflow_run event schedules another pass.
            data = a.fetch(artifact['archive_download_url'], 'application/vnd.github+json')
            with zipfile.ZipFile(io.BytesIO(data)) as archive:
                meta = snapshot_meta(archive)
            if WORKFLOWS[workflow] == 'os':
                if artifact['name'] != os_artifact(meta['tag'], arch_of(meta)):
                    raise ValueError('Candidate name differs from OS version or architecture')
                if meta['tag'] not in public and not meta.get('packages_only'):
                    continue
                same_commit(tag_commit(meta['tag']), meta['commit'])
            else:
                check_addon_artifact(artifact['name'], meta)
            self.candidate(data, WORKFLOWS[workflow], run['head_sha'])
            self.seen.add(artifact['id'])

    def bootstrap(self):
        """Read-only import of legacy releases, including unchanged APK closure."""
        releases = a.releases(a.REPOSITORY, channel='beta')
        selected = {}
        sums = {}
        def old_file(release, name):
            tag = release['tag_name']
            if tag not in sums:
                sums[tag] = a.checksums(a.asset(release, 'SHA256SUMS').decode())
            return a.checked(release, name, sums[tag])

        for r in releases:
            if (match := a.VERSION.fullmatch(r['tag_name'])) and int(match[1]) >= LEGACY_MAJOR:
                branch = LEGACY_ALPINE
                if 'packages.json' in {x['name'] for x in r['assets']}:
                    branch = release_branch(json.loads(old_file(r, 'packages.json')))
                selected[identity('os', r['tag_name'])] = {
                    'kind': 'os', 'tag': r['tag_name'], 'files': {}, 'alpine_branch': branch,
                }
        selected = retained(selected, {r['tag_name'] for r in releases})
        for r in releases:
            key = 'os/' + r['tag_name']
            if key not in selected:
                continue
            files = {n: self.put(n, old_file(r, n)) for n in TECHNICAL if n in {x['name'] for x in r['assets']}}
            for name, size in a.index_packages(self.get(files['APKINDEX.tar.gz'])).items():
                source = next(s for s in releases if name in {x['name'] for x in s['assets']})
                files[name] = self.put(name, old_file(source, name))
                if files[name]['size'] != size:
                    raise ValueError('Legacy package size mismatch')
            self.add('os', r['tag_name'], files, tag_commit(r['tag_name']),
                     alpine_branch=release_branch(selected[key]))
        pins = a.independent_addons(a.REPOSITORY, keep=3)
        # Legacy RustDesk source archives stay in their Releases, where the
        # installed source links point (cleanup keeps them).
        for name, pin in pins.items():
            tag = name[:-4]
            files = {name: self.put(name, addon_packages.checked(name, pin, a.fetch))}
            self.add('addon', tag, files, tag_commit(tag))

    def retained_snapshots(self, snapshots, public):
        result = retained(snapshots, public)
        # Preserve the exact base add-ons used to build every retained OS,
        # even when a newer add-on requires a different major.
        for item in list(result.values()):
            if item['kind'] != 'os' or 'installed-packages.txt' not in item['files']:
                continue
            installed = self.get(item['files']['installed-packages.txt']).decode()
            for line in installed.splitlines():
                name, sep, version = line.partition('=')
                if sep and name in addon_packages.BASE:
                    key = identity('addon', name + '-' + version, arch_of(item))
                    if key in snapshots:
                        result[key] = snapshots[key]
        return result

    def render(self, output, public):
        public = public.copy()
        github_tags = set(public)
        for item in self.snapshots.values():
            if release := packages_release(item):
                if item['tag'] in github_tags:
                    raise ValueError('Package-only update also has a GitHub Release')
                public[item['tag']] = release
        # Forget private snapshots carried over from the old catalog. Their
        # original release artifacts remain available for a later publication.
        eligible = [r for r in public.values() if self.snapshots.get('os/' + r['tag_name'], {}).get('packages_only') or any(
            x['name'] in {source_name(r['tag_name']), a.public_checksum_name(r['tag_name'])} for x in r['assets'])]
        for feed in OS_FEEDS:
            candidates = feed_releases(eligible, feed)
            if candidates and 'os/' + candidates[0]['tag_name'] not in self.snapshots:
                raise ValueError(f"Published OS release {candidates[0]['tag_name']} has no staged packages")
        self.snapshots = self.retained_snapshots(self.snapshots, public)
        # Bind the public downloads and immutable packages to the same commit,
        # including snapshots accepted by a previous version of the publisher.
        for item in self.snapshots.values():
            if item['kind'] == 'os':
                same_commit(item['commit'], tag_commit(item['tag']))
        feeds = []
        for arch in addon_packages.ARCHES:
            items = [i for i in self.snapshots.values() if arch_of(i) == arch]
            if items:
                feeds.extend(self.render_arch(output, public, arch, items))
        # Permanent README links follow public images rather than the frozen bridge.
        shutil.rmtree(output / 'latest-image')
        a.image_badge(output, sorted(public.values(), key=a.order, reverse=True))
        self.write_catalog(output, feeds)

    def render_arch(self, output, public, arch, items):
        releases, pins, payloads = [], {}, {}
        addon_feeds = ADDON_FEEDS[arch]
        for item in items:
            files = item['files']
            if item.get('packages_only'):
                # Historical OTA-only source archives are now supplied on request.
                files.pop(source_name(item['tag']), None)
            for name, f in files.items():
                payloads[BASE + '/' + f['path']] = self.get(f)
            if item['kind'] == 'os' and item['tag'] in public:
                r = public[item['tag']]
                assets = [{'name': n, 'browser_download_url': BASE + '/' + f['path']} for n, f in files.items()]
                sum_url = 'memory:' + item['tag']
                payloads[sum_url] = ''.join(f"{f['sha256']}  {n}\n" for n, f in files.items()).encode()
                assets.append({'name': 'SHA256SUMS', 'browser_download_url': sum_url})
                assets.extend(x for x in r['assets'] if x['name'] != 'SHA256SUMS')
                releases.append({**r, 'assets': assets, '_public_assets': r['assets'],
                                 'alpine_branch': release_branch(item)})
            elif item['kind'] == 'addon':
                name = item['tag'] + '.apk'
                f = files[name]
                # addons.json names where the add-on is served: its feed.
                url = f'{BASE}/{addon_feeds[0]}/{name}'
                payloads[url] = payloads[BASE + '/' + f['path']]
                pins[name] = {'url': url, 'sha256': f['sha256'], 'size': f['size']}
        releases.sort(key=a.order, reverse=True)
        feeds = []
        for feed in OS_FEEDS:
            candidates = feed_releases(releases, feed)
            if not candidates:
                if arch == 'riscv64' and feed in ('', 'legacy'):
                    raise ValueError('Missing legacy OS package snapshot')
                continue
            directory = output / feed
            head = candidates[0]
            branches = dict.fromkeys(map(release_branch, candidates))
            for branch in branches:
                matching = [item for item in candidates if release_branch(item) == branch]
                with tempfile.TemporaryDirectory(dir=output.parent) as temp:
                    # Only the newest branch supplies the channel's landing page.
                    dest = directory if arch == 'riscv64' and branch == release_branch(head) else Path(temp)
                    a.assemble(dest, matching, 1, branch, a.ROOT / 'firmware/alpine/keys',
                               fetch=lambda url: payloads[url], channel='beta' if feed == 'beta' else 'stable',
                               base=pins, prefix=feed, addon_feed=addon_feeds[0], arch=arch)
                    relative = Path('alpine') / ('v' + branch) / arch
                    if dest != directory:
                        (directory / relative.parent).mkdir(parents=True, exist_ok=True)
                        shutil.move(dest / relative, directory / relative)
                    feeds.append(directory / relative)
            tag = head['tag_name']
            if self.snapshots[identity('os', tag, arch)].get('packages_only') and arch == 'riscv64':
                index = directory / 'index.html'
                index.write_text(index.read_text() + '<p><a href="' + BASE +
                                 '/updates/' + tag + '/">Source and checksums</a></p>\n')
        # Also without add-ons: the devices of this directory read its index.
        for feed in addon_feeds:
            a.assemble_addons(output, feed, pins, fetch=lambda url: payloads[url])
            feeds.append(output / feed)
        for item in items:
            if not item.get('packages_only'):
                continue
            tag = item['tag']
            directory = output / 'updates' / tag
            if arch != 'riscv64':
                directory /= arch
            directory.mkdir(parents=True)
            source_link = (f'<a href="https://github.com/{a.REPOSITORY}/issues/new?title=Source%20request%20{tag}">'
                           'Request corresponding source</a> · ')
            (directory / 'SHA256SUMS').write_text(''.join(
                f"{f['sha256']}  {name}\n" for name, f in sorted(item['files'].items())))
            (directory / 'index.html').write_text(
                '<!doctype html><meta charset="utf-8">'
                f'<title>NanoKVM OS {escape(tag)}</title><h1>NanoKVM OS {escape(tag)}</h1>'
                '<p>Package update. Install through Settings → System → Updates.</p>'
                f'<p>{source_link}'
                '<a href="SHA256SUMS">SHA-256 checksums</a> · '
                f'<a href="https://github.com/{a.REPOSITORY}/tree/{item["commit"]}">Source commit</a></p>\n')
        return feeds

    def write_catalog(self, output, feeds):
        # An APK a feed serves byte for byte is stored once, as that feed
        # file; the rest (pending OS releases, indexes, metadata) as objects.
        # Pages has no links or redirects, so the catalog records the feed
        # path. The sign job rewrites only Packages.adb, never an APK.
        self.served = {}
        for item in self.snapshots.values():
            for f in item['files'].values():
                name = f['path'].rsplit('/', 1)[1]
                feed = next((p for p in (d / name for d in feeds) if name.endswith('.apk') and p.is_file()
                             and p.stat().st_size == f['size']
                             and hashlib.sha256(p.read_bytes()).hexdigest() == f['sha256']), None)
                if feed:
                    self.served[f['path']] = feed.relative_to(output).as_posix()
                    continue
                target = output / f['path']
                target.parent.mkdir(parents=True, exist_ok=True)
                if not target.exists():
                    shutil.copyfile(self.cache / f['path'], target)
        # WinGet reviews and upgrades follow their own schedule. A published
        # installer keeps its URL even when no OS snapshot pins its APK.
        for name, digest in self.winget.items():
            if (not re.fullmatch(r'agent/windows/[0-9]+(?:\.[0-9]+){3}/NanoKVM-OS-Agent-Setup-Windows\.exe', name)
                    or not re.fullmatch('[a-f0-9]{64}', digest)):
                raise ValueError('Invalid WinGet catalog entry')
            data = a.fetch(f'{BASE}/{name}?sha256={digest}')
            if hashlib.sha256(data).hexdigest() != digest:
                raise ValueError(f'Published installer checksum mismatch: {name}')
            target = output / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
        catalog = output / CATALOG
        catalog.parent.mkdir(parents=True, exist_ok=True)
        catalog.write_text(json.dumps({'schema': 1, 'snapshots': self.snapshots,
                                       'winget': self.winget, 'served': self.served, 'artifacts': sorted(self.seen)}, sort_keys=True) + '\n')
        # The complete tree, documentation included, is checked by --check-pages;
        # this refuses an oversized store before the rest of the run.
        total = site_size(output)
        if total > LIMIT:
            raise ValueError(f'Pages site {total} bytes exceeds {LIMIT}; deployment refused')
        print(f'Pages: {len(self.snapshots)} snapshots, {total:,} bytes without the documentation')


def site_size(site):
    return sum(p.stat().st_size for p in Path(site).rglob('*') if p.is_file())


def repositories(site):
    """The APK repositories of a Pages tree: the directories the sign job signs."""
    site = Path(site)
    repos = {site / feed for feed in ADDON_FEEDS['riscv64']}
    for pattern in ('alpine/v*/*', '*/alpine/v*/*', 'addons/[!v]*', 'addons/v*/*'):
        for path in site.glob(pattern):
            if path.is_dir():
                addon_packages.architecture(path.name)
                repos.add(path)
    return sorted(repos)


def check_pages(site, signed, carried=False):
    """The tree Pages receives: package store, repositories and documentation, within LIMIT.

    Before signing, every repository has its pending index; after, its signed
    index and no pending one. A documentation run carries over the deployed
    repositories, so a site from before an add-on address was introduced passes
    with the older one.
    """
    site = Path(site)
    addon_feeds = [site / feed for feed in ADDON_FEEDS['riscv64']]
    absent = {d for d in addon_feeds if not d.exists()} if carried and any(d.is_dir() for d in addon_feeds) else set()
    missing = [p for p in ('index.html', CATALOG, 'docs/index.html') if not (site / p).is_file()]
    for repo in repositories(site):
        if repo in absent:
            continue
        if not (repo / ('Packages.adb' if signed else 'Packages.pending.adb')).is_file():
            missing.append(repo.relative_to(site).as_posix() + '/Packages' + ('' if signed else '.pending') + '.adb')
        if signed and (repo / 'Packages.pending.adb').exists():
            raise ValueError(f'Unsigned index left in {repo.relative_to(site)}')
    if not any(site.glob('alpine/v*/riscv64')):
        missing.append('alpine/v*/riscv64')
    if missing:
        raise ValueError('Pages tree lacks ' + ', '.join(missing))
    for p in (site / 'docs').rglob('*'):
        if p.is_symlink() or not (p.is_file() or p.is_dir()):
            raise ValueError(f'Documentation entry is not a regular file or directory: {p.relative_to(site)}')
    total = site_size(site)
    if total > LIMIT:
        raise ValueError(f'Pages site {total} bytes exceeds {LIMIT}; deployment refused')
    if total > LIMIT * 7 // 10:
        # Sources are never pruned: act before the limit blocks every update.
        print(f'::warning::Pages site {total:,} bytes is over 70% of the {LIMIT:,} byte limit')
    print(f'Pages tree: {total:,} bytes, documentation {site_size(site / "docs"):,}')


def read_catalog():
    # Pages caches the mutable catalog for ten minutes. Immutable object URLs
    # can remain cached; each catalog read must observe the latest deployment.
    return json.loads(a.fetch(BASE + '/' + CATALOG + '?fresh=' + uuid.uuid4().hex))


def commit_sha(value):
    if not isinstance(value, str) or not re.fullmatch(r'[0-9a-f]{40}', value):
        raise ValueError('A full source commit is required')
    return value


def source_name(tag):
    return f'NanoKVM-OS-{tag}-source.tar.xz'


def packages_release(item):
    """Return release-shaped metadata for a production package-only snapshot."""
    if not item.get('packages_only'):
        if 'published_at' in item:
            raise ValueError('Publication time requires package-only mode')
        return None
    if item['packages_only'] is not True or item['kind'] != 'os':
        raise ValueError('Invalid package-only publication')
    identity(item['kind'], item['tag'], arch_of(item))
    commit_sha(item['commit'])
    datetime.strptime(item['published_at'], '%Y-%m-%dT%H:%M:%SZ')
    return {'tag_name': item['tag'], 'draft': False,
            'prerelease': bool(a.VERSION.fullmatch(item['tag'])[4]),
            'published_at': item['published_at'], 'assets': []}


def snapshot_meta(archive):
    if archive.getinfo('snapshot.json').file_size > 4096:
        raise ValueError('Oversized snapshot metadata')
    meta = json.loads(archive.read('snapshot.json'))
    identity(meta['kind'], meta['tag'], arch_of(meta))
    commit_sha(meta['commit'])
    packages_release(meta)
    return meta


def tag_commit(tag):
    ref = json.loads(a.fetch(f'https://api.github.com/repos/{a.REPOSITORY}/git/ref/tags/{tag}', 'application/vnd.github+json'))['object']
    for _ in range(8):
        if ref['type'] == 'commit':
            return commit_sha(ref['sha'])
        if ref['type'] != 'tag':
            break
        ref = json.loads(a.fetch(f'https://api.github.com/repos/{a.REPOSITORY}/git/tags/{ref["sha"]}', 'application/vnd.github+json'))['object']
    raise ValueError(f'Tag does not resolve to a commit: {tag}')


def same_commit(actual, expected):
    if commit_sha(actual) != commit_sha(expected):
        raise ValueError(f'Version commit mismatch: {actual} differs from {expected}')


def trusted_run(run, kind=None):
    workflow = run['path'].removeprefix('.github/workflows/')
    branch = run['head_branch']
    if branch == 'v4':
        allowed_ref = workflow == 'release.yml' and run['event'] == 'workflow_dispatch'
    else:
        allowed_ref = branch == 'main' or (workflow == 'release.yml' and
                      re.fullmatch(r'(release/\d+\.\d+|v\d+\.\d+\.\d+(?:-beta(?:\.[1-9]\d*)?)?)', branch))
    return (workflow in WORKFLOWS and (kind is None or WORKFLOWS[workflow] == kind)
            and run['event'] in ('workflow_dispatch', 'push')
            and run['head_repository']['full_name'] == a.REPOSITORY and bool(allowed_ref))


def already_staged(tag, commit, packages_only=False, arch='riscv64'):
    # Only production uses this; dry runs never call --stage.
    try:
        catalog = read_catalog()
        key = identity('os', tag, arch)
        if key in catalog['snapshots']:
            item = catalog['snapshots'][key]
            same_commit(item['commit'], commit)
            if bool(item.get('packages_only')) != packages_only:
                raise ValueError('Cannot change an existing publication mode')
            return True
    except urllib.error.HTTPError as error:
        if error.code != 404:
            raise
    page = 1
    while True:
        batch = json.loads(a.fetch(f'https://api.github.com/repos/{a.REPOSITORY}/actions/artifacts?per_page=100&page={page}', 'application/vnd.github+json'))['artifacts']
        for artifact in batch:
            if artifact['name'] == os_artifact(tag, arch) and not artifact['expired']:
                run_id = artifact['workflow_run']['id']
                run = json.loads(a.fetch(f'https://api.github.com/repos/{a.REPOSITORY}/actions/runs/{run_id}', 'application/vnd.github+json'))
                if trusted_run(run, 'os'):
                    with zipfile.ZipFile(io.BytesIO(a.fetch(artifact['archive_download_url'], 'application/vnd.github+json'))) as archive:
                        meta = snapshot_meta(archive)
                    if meta['kind'] != 'os' or meta['tag'] != tag or arch_of(meta) != arch:
                        raise ValueError('Candidate metadata differs from its artifact name')
                    same_commit(meta['commit'], run['head_sha'])
                    same_commit(meta['commit'], commit)
                    if bool(meta.get('packages_only')) != packages_only:
                        raise ValueError('Cannot change an existing publication mode')
                    return True
        if len(batch) < 100:
            return False
        page += 1


def stage(directory, kind, tag, commit, packages_only=False, arch='riscv64'):
    """Add transport metadata only after the production build has passed checks."""
    identity(kind, tag, arch)
    commit_sha(commit)
    if packages_only and kind != 'os':
        raise ValueError('Package-only mode requires an OS snapshot')
    if kind == 'os' and os.environ.get('GITHUB_ACTIONS') == 'true' and already_staged(tag, commit, packages_only, arch):
        print(f'{tag}: reusing the original staged packages')
        with open(os.environ['GITHUB_OUTPUT'], 'a') as output:
            output.write('upload=false\n')
        return
    directory = Path(directory)
    if (directory / 'snapshot.json').exists():
        raise ValueError('Candidate already staged')
    for p in directory.iterdir():
        filename(p.name)
        if not p.is_file() or p.is_symlink():
            raise ValueError('Candidate must contain regular files only')
    sums = a.checksums((directory / 'SHA256SUMS').read_text())
    if set(sums) != {p.name for p in directory.iterdir()} - {'SHA256SUMS'}:
        raise ValueError('Incomplete candidate checksums')
    for name, sha in sums.items():
        if hashlib.sha256((directory / name).read_bytes()).hexdigest() != sha:
            raise ValueError(f'Candidate checksum mismatch: {name}')
    meta = {'kind': kind, 'tag': tag, 'commit': commit}
    if arch != 'riscv64':
        meta['arch'] = arch
    if packages_only:
        meta.update(packages_only=True, published_at=datetime.now(timezone.utc).strftime('%Y-%m-%dT%H:%M:%SZ'))
    (directory / 'snapshot.json').write_text(json.dumps(meta) + '\n')
    if os.environ.get('GITHUB_OUTPUT'):
        with open(os.environ['GITHUB_OUTPUT'], 'a') as output:
            output.write('upload=true\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path)
    parser.add_argument('--bootstrap', action='store_true', help='explicit first import from legacy Releases')
    parser.add_argument('--no-ingest', action='store_true', help='read-only legacy/site validation')
    parser.add_argument('--stage', type=Path)
    parser.add_argument('--kind', choices=['os', 'addon'])
    parser.add_argument('--tag')
    parser.add_argument('--arch', choices=tuple(addon_packages.ARCHES), default='riscv64')
    parser.add_argument('--packages-only', action='store_true', help='publish an OS update only in Pages')
    parser.add_argument('--commit', default=os.environ.get('GITHUB_SHA'))
    parser.add_argument('--check-pages', type=Path, metavar='SITE', help='check the complete tree Pages receives')
    parser.add_argument('--signed', action='store_true', help='with --check-pages: the indexes are signed')
    parser.add_argument('--carried', action='store_true', help='with --check-pages: the repositories come from the deployed site')
    args = parser.parse_args()
    if args.check_pages:
        check_pages(args.check_pages, args.signed, args.carried)
        return
    if args.stage:
        stage(args.stage, args.kind, args.tag, args.commit, args.packages_only, args.arch)
        return
    if not args.output:
        parser.error('--output required')
    with tempfile.TemporaryDirectory() as tmp:
        store = Store(tmp)
        try:
            store.load()
        except urllib.error.HTTPError as error:
            if error.code != 404 or not args.bootstrap:
                raise
            store.bootstrap()
        public = {r['tag_name']: r for r in inventory()
                  if not r['draft'] and r.get('published_at') and a.VERSION.fullmatch(r['tag_name'])}
        if not args.no_ingest:
            store.ingest(public)
        store.render(args.output, public)


if __name__ == '__main__':
    main()
