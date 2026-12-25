#!/usr/bin/env python3
"""The version of the next release, for the Release workflow's button.

  v4 selects 4.x and main everything after it. Patch and minor follow the newest
  release of that line, and major, only from main, starts the next X.0.0.
  The first stable release uses the declared stable baseline for its line,
  or X.0.0 when the baseline belongs to another line or is a prerelease.
  A release/X.Y branch can only patch that specific minor line.

Drafts reserve versions. Stable ignores beta releases. --channel beta uses
the next stable base with -beta first, then -beta.N tags and matching APK versions; final stable
supersedes its betas. Each channel follows its newest line, so a beta for an
older target is refused once a newer beta exists. SD images use the OS release
version; their presence and historical names do not affect version selection.

Reads the JSON of GitHub's release list (drafts included) on standard input and
prints key=value lines for $GITHUB_OUTPUT: version, apk_version,
and previous (the release the notes start from).
"""
import argparse
import json
import re
import sys

from release_assets import LEGACY_MAJOR, is_current, newer_public_os

RELEASE = re.compile(r'v(\d+)\.(\d+)\.(\d+)')
BETA = re.compile(r'v(\d+)\.(\d+)\.(\d+)-beta(?:\.([1-9][0-9]*))?')
BRANCH = re.compile(r'release/(\d+)\.(\d+)')


def next_release(releases, kind, ref, channel='stable', baseline=''):
    if channel not in ('stable', 'beta'):
        raise ValueError('unknown release channel')
    stable = [r for r in releases if not r.get('prerelease') and not BETA.fullmatch(r['tag_name'])]
    if channel == 'beta':
        result = next_release(stable, kind, ref, baseline=baseline)
        target = result['version']
        base = tuple(map(int, RELEASE.fullmatch(target).groups()))
        if base[0] == LEGACY_MAJOR:
            raise ValueError('v4 publishes stable updates to the legacy channel only')
        if any(is_current(r['tag_name']) and tuple(map(int, m.groups()[:3])) > base for r in releases
               if (m := BETA.fullmatch(r['tag_name']))):
            raise ValueError('a newer beta target already exists; use its release line')
        candidates = [r for r in releases if (m := BETA.fullmatch(r['tag_name']))
                      and 'v' + '.'.join(m.groups()[:3]) == target]
        number = max((int(BETA.fullmatch(r['tag_name'])[4] or 0) for r in candidates), default=-1) + 1
        published = [r for r in candidates if not r['draft']]
        if published:
            result['previous'] = max(published, key=lambda r: int(BETA.fullmatch(r['tag_name'])[4] or 0))['tag_name']
        result['version'] += f'-beta.{number}' if number else '-beta'
        result['apk_version'] += f'_beta{number}' if number else '_beta'
        return result
    releases = stable
    versions = [tuple(map(int, m.groups())) for r in releases if (m := RELEASE.fullmatch(r['tag_name']))]
    if ref in ('main', 'v4'):
        current = ref == 'main'
        if kind == 'major' and not current:
            raise ValueError('v4 stays on 4.x; release a new major from main')
        line = [v for v in versions if (v[0] > LEGACY_MAJOR if current else v[0] == LEGACY_MAJOR)]
        if line:
            major, minor, patch = max(line)
            version = {'patch': (major, minor, patch + 1), 'minor': (major, minor + 1, 0),
                       'major': (major + 1, 0, 0)}[kind]
        else:
            initial = RELEASE.fullmatch(baseline)
            first = LEGACY_MAJOR + current
            version = (tuple(map(int, initial.groups()))
                       if initial and (is_current(baseline) if current else int(initial[1]) == LEGACY_MAJOR)
                       else (first, 0, 0))
    elif m := BRANCH.fullmatch(ref):
        if kind != 'patch':
            raise ValueError('a release branch takes patch releases only')
        branch = tuple(map(int, m.groups()))
        line = [v for v in versions if v[:2] == branch]
        # Devices after 4.x follow one feed across majors.
        newer = [v for v in versions if v[:2] > branch and (v[0] == branch[0] or branch[0] > LEGACY_MAJOR)]
        if newer:
            raise ValueError(f'v{".".join(map(str, max(newer)))} is released already; devices follow the '
                             'newest line, so they would never receive a patch of an older one')
        if not line:
            raise ValueError(f'no vX.Y.Z release to follow on {ref}')
        major, minor, patch = max(line)
        version = (major, minor, patch + 1)
    else:
        raise ValueError(f'release from main, v4 or a release/X.Y branch, not {ref}')
    if version in versions:
        raise ValueError(f'v{".".join(map(str, version))} exists already')
    published = [tuple(map(int, m.groups())) for r in releases if not r['draft']
                 and (m := RELEASE.fullmatch(r['tag_name']))]
    # A draft reserves its version, but may have no tag until publication.
    # For the first published release of a line, include changes since the
    # latest published earlier line.
    previous_line = [v for v in published if v[:2] == version[:2] and v < version]
    previous = max(previous_line or [v for v in published if v < version], default=None)
    text = '.'.join(map(str, version))
    return {'version': 'v' + text, 'apk_version': text,
            'previous': 'v' + '.'.join(map(str, previous)) if previous else ''}


def with_pages(releases):
    # Tags reserve versions while the Pages deployment is still pending.
    from pages_store import read_catalog, packages_release, a
    import urllib.error
    by_tag = {r['tag_name']: r for r in releases}
    try:
        catalog = read_catalog()
    except urllib.error.HTTPError as error:
        if error.code != 404:
            raise
        catalog = {'snapshots': {}}
    for item in catalog['snapshots'].values():
        if release := packages_release(item):
            by_tag.setdefault(release['tag_name'], release)
    refs = json.loads(a.fetch(f'https://api.github.com/repos/{a.REPOSITORY}/git/matching-refs/tags/v',
                              'application/vnd.github+json'))
    for ref in refs:
        tag = ref['ref'].removeprefix('refs/tags/')
        if RELEASE.fullmatch(tag) or BETA.fullmatch(tag):
            by_tag.setdefault(tag, {'tag_name': tag, 'draft': True,
                                    'prerelease': bool(BETA.fullmatch(tag))})
    return list(by_tag.values())


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--baseline', default='', help='declared OS version from release.env')
    parser.add_argument('--channel', choices=('stable', 'beta'), default='stable')
    parser.add_argument('--kind', choices=('patch', 'minor', 'major'), required=True)
    parser.add_argument('--ref', required=True)
    parser.add_argument('--pages', action='store_true', help='include package-only updates and reserved tags')
    parser.add_argument('--packages-only', action='store_true', help='require a deliverable OTA update')
    args = parser.parse_args()
    try:
        releases = json.load(sys.stdin)
        if args.pages:
            releases = with_pages(releases)
        values = next_release(releases, args.kind, args.ref, args.channel, args.baseline)
        if args.packages_only:
            current = is_current(values['version'])
            head = newer_public_os([r for r in releases if is_current(r['tag_name']) == current],
                                   values['version'], include_beta=args.channel == 'beta')
            if head:
                raise ValueError(f"{values['version']} cannot advance the {args.channel} feed past {head}; "
                                 "disable packages_only and publish a regular maintenance release")
    except ValueError as error:
        sys.exit(f'next-release: {error}')
    for key, value in values.items():
        print(f'{key}={value}')


if __name__ == '__main__':
    main()
