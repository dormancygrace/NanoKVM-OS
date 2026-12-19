#!/usr/bin/env python3
"""Plan (default) or apply legacy package cleanup AFTER a verified Pages migration.
OS releases, their Git tags, images, migration archives and sources are preserved.
"""
import argparse
import json
from pathlib import Path
import re
import subprocess
import tempfile

import addon_packages
import pages_store as store
from release_assets import TECHNICAL, STORAGE_PREFIX


def plan(releases):
    result = []
    for release in releases:
        tag = release['tag_name']
        if release['draft']:
            continue
        if tag.startswith('nanokvm-rustdesk-') and addon_packages.TAG.fullmatch(tag):
            # Already installed APKs have immutable GitHub source URLs.
            # Preserve these legacy source releases; remove binary assets only.
            assets = [a for a in release['assets'] if a['name'] in TECHNICAL or a['name'].endswith('.apk')]
            if assets:
                result.append({'tag': tag, 'assets': assets})
        elif (addon_packages.TAG.fullmatch(tag) or
                (tag.startswith(STORAGE_PREFIX) and store.a.VERSION.fullmatch(tag[len(STORAGE_PREFIX):]))):
            result.append({'release': release['id'], 'tag': tag})
        elif re.fullmatch(r'v[0-9][A-Za-z0-9.-]*', tag):
            assets = [a for a in release['assets'] if a['name'] in TECHNICAL or a['name'].endswith('.apk')]
            if assets:
                result.append({'tag': tag, 'assets': assets})
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--apply', action='store_true')
    parser.add_argument('--apk', default='apk', help='host apk-tools 3, required for --apply')
    args = parser.parse_args()
    releases = store.inventory()
    changes = plan(releases)
    print(json.dumps(changes, indent=2))
    if not args.apply:
        return
    # Fail before the first deletion if any retained object is missing or the
    # deployed stable/beta/add-on indexes do not verify with our public keys.
    with tempfile.TemporaryDirectory() as temporary:
        s = store.Store(temporary)
        s.load()
        public = {r['tag_name'] for r in releases if not r['draft'] and r.get('published_at')}
        public.update(i['tag'] for i in s.snapshots.values() if store.packages_release(i))
        if not s.snapshots or s.retained_snapshots(s.snapshots, public) != s.snapshots:
            raise ValueError('Pages catalog is empty or has not applied retention')
        # Require all legacy snapshots that migration promises to preserve.
        required = {}
        for r in releases:
            if (not r['draft'] and (m := store.a.VERSION.fullmatch(r['tag_name'])) and m[1] in ('4', '5') and
                    any(x['name'] in {store.source_name(r['tag_name']), store.a.public_checksum_name(r['tag_name'])} for x in r['assets'])):
                key = store.identity('os', r['tag_name'])
                if key not in s.snapshots:
                    # Pruned releases still have source archives. Use their own
                    # branch when testing whether retention should have kept them.
                    tag = r['tag_name']
                    url = f'https://api.github.com/repos/{store.a.REPOSITORY}/contents/platform/sources.lock?ref={tag}'
                    lock = store.a.fetch(url, 'application/vnd.github.raw+json').decode()
                    match = re.search(r'^alpine\s+\S+/alpine/v([0-9]+[.][0-9]+)/releases/', lock, re.M)
                    if not match:
                        raise ValueError(f'{tag}: missing Alpine minirootfs branch')
                    required[key] = dict(kind='os', tag=tag, files={}, alpine_branch=match[1])
        for r in releases:
            if not r['draft'] and addon_packages.TAG.fullmatch(r['tag_name']):
                key = store.identity('addon', r['tag_name'])
                required[key] = dict(kind='addon', tag=r['tag_name'], files={})
        # Include newer Pages-only versions before deciding what is obsolete.
        required.update(s.snapshots)
        if not s.retained_snapshots(required, public).keys() <= s.snapshots.keys():
            raise ValueError('Pages migration is incomplete')
        for item in s.snapshots.values():
            for f in item['files'].values():
                s.get(f)
        feeds = set()
        for arch in addon_packages.ARCHES:
            items = [i for i in s.snapshots.values() if store.arch_of(i) == arch]
            available = [dict(tag_name=i['tag'], alpine_branch=store.release_branch(i))
                         for i in items if i['kind'] == 'os' and i['tag'] in public]
            if any(i['kind'] == 'addon' for i in items):
                feeds.add(Path(store.a.ADDON_DIR) / ('v' + store.ADDON_BRANCHES[arch]) / arch)
            for feed in store.OS_FEEDS:
                for release in store.feed_releases(available, feed):
                    feeds.add(Path(feed) / 'alpine' / ('v' + release['alpine_branch']) / arch)
        for feed in sorted(feeds):
            data = store.a.fetch(f'{store.BASE}/{feed.as_posix()}/Packages.adb')
            index = Path(temporary) / 'Packages.adb'
            index.write_bytes(data)
            subprocess.run([args.apk, '--keys-dir', str(store.a.ROOT / 'firmware/alpine/keys'),
                            'verify', str(index)], check=True)
        by_tag = {r['tag_name']: r for r in releases}
        for item in changes:
            if 'release' in item:
                subprocess.run(['gh', 'api', '--method', 'DELETE',
                                f'repos/{store.a.REPOSITORY}/releases/{item["release"]}'], check=True)
                continue
            release = by_tag[item['tag']]
            removed = {a['name'] for a in item['assets']}
            sums_asset = next((a for a in release['assets'] if a['name'] == 'SHA256SUMS'), None)
            if sums_asset:
                # Retain the original hashes of all remaining user downloads.
                sums = store.a.checksums(store.a.fetch(sums_asset['browser_download_url']).decode())
                path = Path(temporary) / 'SHA256SUMS'
                path.write_text(''.join(f'{sha}  {name}\n' for name, sha in sums.items() if name not in removed))
                subprocess.run(['gh', 'release', 'upload', item['tag'], '--repo', store.a.REPOSITORY,
                                '--clobber', str(path)], check=True)
            for asset in item['assets']:
                subprocess.run(['gh', 'api', '--method', 'DELETE',
                                f'repos/{store.a.REPOSITORY}/releases/assets/{asset["id"]}'], check=True)


if __name__ == '__main__':
    main()
