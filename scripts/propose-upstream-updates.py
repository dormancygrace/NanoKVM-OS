#!/usr/bin/env python3
"""Create opt-in draft PRs for configured upstream dependencies."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import sys
import urllib.parse
import urllib.request

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'platform/llvm'))
from llvm_release import kernel_version_code, release_pins

spec = importlib.util.spec_from_file_location('kernel_proposals', ROOT / 'scripts/propose-kernel-update.py')
publisher = importlib.util.module_from_spec(spec)
spec.loader.exec_module(publisher)
upstream = publisher.upstream
MODES = {'archive-pin', 'apkbuild-pin', 'git-pin', 'llvm-pin', 'review'}
CHANGED = {'update available', 'upstream changes',
           'review branch divergence', 'review upstream replacement'}


def branch_for(identifier, target):
    digest = hashlib.sha256(target.encode()).hexdigest()[:16]
    return publisher.BRANCH_PREFIX + 'upstream-' + identifier + '-' + digest


def policies(root=ROOT):
    sources = json.loads((root / '.github/upstream-watch.json').read_text())['sources']
    selected = [s for s in sources if s.get('pull_request')]
    ids = []
    for source in selected:
        policy = source['pull_request']
        if policy['mode'] not in MODES or not re.fullmatch(r'[a-z0-9-]+', policy['id']):
            raise ValueError('Invalid PR policy: ' + source['name'])
        ids.append(policy['id'])
        if policy['mode'] == 'apkbuild-pin':
            if not source['path'].endswith('/APKBUILD'):
                raise ValueError('An APKBUILD pin update requires the recipe path')
        elif policy['mode'] == 'llvm-pin':
            if source['path'] != LLVM_FETCH or source['kind'] != 'github-commit':
                raise ValueError('The LLVM pin update follows a commit in ' + LLVM_FETCH)
        elif policy['mode'] != 'review' and 'lock_entry' not in source:
            raise ValueError('A pin update requires a source-lock entry')
    if len(ids) != len(set(ids)):
        raise ValueError('Duplicate upstream PR identifiers')
    aic = next(s for s in selected if s['name'] == 'aic8800')
    if aic['repo'] != 'radxa-pkg/aic8800':
        raise ValueError('AIC8800 must track radxa-pkg/aic8800')
    return selected


class HTTPSRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        if urllib.parse.urlparse(newurl).scheme != 'https':
            raise ValueError('Refusing a non-HTTPS archive redirect')
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def archive_hash(url, algorithm='sha256'):
    """Hash bytes only: no archive extraction, package code or credentials."""
    if urllib.parse.urlparse(url).scheme != 'https':
        raise ValueError('Expected an HTTPS source archive')
    digest = hashlib.new(algorithm)
    size = 0
    with urllib.request.build_opener(HTTPSRedirect).open(url, timeout=40) as response:
        while chunk := response.read(1024 * 1024):
            size += len(chunk)
            if size > 256 * 1024 * 1024:
                raise ValueError('Source archive exceeds 256 MiB')
            digest.update(chunk)
    if not size:
        raise ValueError('Empty source archive')
    return digest.hexdigest()


def git_paths(repo, commit, paths):
    """Resolve exactly the subtrees/blobs selected by sources.lock."""
    if not re.fullmatch('[0-9a-f]{40}', commit):
        raise ValueError('Expected a full upstream commit ID')
    root = upstream.github('repos/' + repo + '/git/commits/' + commit)['tree']['sha']
    cache = {}
    output = {}
    for path in paths:
        sha, kind = root, 'tree'
        if path != '.':
            for part in path.split('/'):
                if part in ('', '.', '..') or kind != 'tree':
                    raise ValueError('Invalid locked Git path: ' + path)
                if sha not in cache:
                    data = upstream.github('repos/' + repo + '/git/trees/' + sha)
                    if data.get('truncated'):
                        raise ValueError('Truncated Git tree')
                    cache[sha] = data['tree']
                matches = [entry for entry in cache[sha] if entry['path'] == part]
                if len(matches) != 1 or matches[0]['type'] not in ('tree', 'blob'):
                    raise ValueError('Missing or unsupported Git object: ' + path)
                sha, kind = matches[0]['sha'], matches[0]['type']
        if not re.fullmatch('[0-9a-f]{40}', sha):
            raise ValueError('Invalid Git object ID')
        output[path] = sha
    return output


def archive_tree(repo, root):
    """Hash the files that remain when git archive omits submodule contents."""
    data = upstream.github(f'repos/{repo}/git/trees/{root}?recursive=1')
    if data.get('truncated') or data['sha'] != root:
        raise ValueError('Incomplete or mismatched Git tree')
    files = {}
    for entry in data['tree']:
        if entry['type'] in ('tree', 'commit'):
            continue
        if entry['type'] != 'blob' or entry['mode'] not in ('100644', '100755', '120000'):
            raise ValueError('Unexpected Git tree entry: ' + entry['path'])
        directory = files
        *parts, name = entry['path'].encode().split(b'/')
        for part in parts:
            directory = directory.setdefault(part, {})
        directory[name] = (entry['mode'].encode(), bytes.fromhex(entry['sha']))

    def tree_id(directory):
        # Git sorts subtrees as though their names ended in a slash.
        body = bytearray()
        for name in sorted(directory, key=lambda k: k + b'/' if isinstance(directory[k], dict) else k):
            item = directory[name]
            mode, oid = (b'40000', tree_id(item)) if isinstance(item, dict) else item
            body.extend(mode + b' ' + name + b'\0' + oid)
        return hashlib.sha1(b'tree %d\0' % len(body) + body, usedforsecurity=False).digest()

    return tree_id(files).hex()


def pin_submodules(source, commit, lock):
    """Resolve the release's gitlinks and verify each tree in its expected repository."""
    evidence = {}
    for name, repo in source['submodules'].items():
        url = f'https://github.com/{repo}.git'
        path = f'deps/{name}'
        link = upstream.github(f"repos/{source['repo']}/contents/{path}?ref={commit}")
        if (link.get('type') not in ('submodule', 'file') or link.get('path') != path
                or link.get('submodule_git_url') != url):
            raise ValueError('Unexpected release submodule: ' + path)
        sha = link['sha']
        tree = git_paths(repo, sha, ['.'])['.']
        pattern = (r'^(' + re.escape(name) + r'[ \t]+' + re.escape(url)
                   + r'[ \t]+)([0-9a-f]{40})([ \t]+\.=)[0-9a-f]{40}$')
        matches = re.findall(pattern, lock, re.MULTILINE)
        if len(matches) != 1:
            raise ValueError('Expected one locked submodule: ' + name)
        lock = re.sub(pattern, lambda m: m[1] + sha + m[3] + tree,
                      lock, flags=re.MULTILINE)
        evidence[name] = dict(previous=matches[0][1], commit=sha, tree=tree)
    return lock, evidence


def git_target(source, result):
    if source['kind'] == 'github-commit':
        return result['latest']
    if source['kind'] == 'github-release-commit':
        return result['upstream_commit']
    else:
        tags = upstream.github_tags(source['repo'])
        matches = [tag['name'] for tag in tags
                   if re.fullmatch(source['upstream_pattern'], tag['name'])
                   and re.fullmatch(source['upstream_pattern'], tag['name'])[1] == result['latest']]
        if not matches:
            raise ValueError('No matching upstream release tag')
        ref = max(matches)
    return upstream.github('repos/' + source['repo'] + '/commits/' +
                           urllib.parse.quote(ref, safe=''))['sha']


def apk_revision(text, path):
    revisions = re.findall(r'^pkgrel=(.*)$', text, re.MULTILINE)
    if len(revisions) != 1 or not re.fullmatch(r'[0-9]+', revisions[0]):
        raise ValueError('Expected a single numeric pkgrel in ' + path)
    return int(revisions[0])


def apkbuild_changes(source, result, root=ROOT):
    """An APKBUILD whose first source is the upstream archive: pkgver, pkgrel 0
    and that archive's sha512 for the new release. The recipe is read as text,
    never run."""
    path = source['path']
    text = (root / path).read_text()
    current, latest = result['current'], result['latest']
    if re.findall(r'^pkgver=(.*)$', text, re.MULTILINE) != [current]:
        raise ValueError('Expected a single pkgver=' + current + ' in ' + path)
    apk_revision(text, path)
    entry = re.search(r'^source="([^\s"]+)::(https://[^\s"]+)"?$', text, re.MULTILINE)
    if not entry:
        raise ValueError('Expected the upstream archive as the first source of ' + path)
    # Only simple, unquoted assignments are supported. Resolve references
    # separately so repeated variable names never introduce parser backtracking.
    variables = dict(re.findall(r'^([A-Za-z_]\w*)=([A-Za-z0-9_./+${}-]+)$', text, re.MULTILINE))

    def expand(value, version):
        known = dict(variables, pkgver=version)
        for _ in range(4):
            value = re.sub(r'\$\{([A-Za-z_]\w*)\}|\$([A-Za-z_]\w*)',
                           lambda m: known.get(m[1] or m[2], m[0]), value)
        if '$' in value:
            raise ValueError('Cannot expand ' + value)
        return value

    old_name, new_name = expand(entry[1], current), expand(entry[1], latest)
    url = expand(entry[2], latest)
    if current != latest and url == expand(entry[2], current):
        raise ValueError('Archive URL does not change with pkgver in ' + path)
    line = re.compile(r'^[0-9a-f]{128}  ' + re.escape(old_name) + r'$', re.MULTILINE)
    if len(line.findall(text)) != 1:
        raise ValueError('Expected a single sha512 line for ' + old_name)
    checksum = archive_hash(url, 'sha512')
    text = line.sub(lambda _: checksum + '  ' + new_name, text)
    text = re.sub(r'^pkgver=' + re.escape(current) + r'$', 'pkgver=' + latest, text, flags=re.MULTILINE)
    text = re.sub(r'^pkgrel=[0-9]+$', 'pkgrel=0', text, flags=re.MULTILINE)
    return {path: text}, dict(archive=url, sha512=checksum)


LLVM_FETCH = 'platform/llvm/fetch'


def llvm_kernel_config(config, version, revision):
    # Only the tool identifiers are predictable. The release build still compares
    # the full olddefconfig output, including all compiler feature probes.
    if not re.fullmatch('[0-9a-f]{40}', revision):
        raise ValueError('Invalid LLVM release commit')
    repo = 'https://github.com/llvm/llvm-project'
    config = publisher.replace_once(
        config, r'^CONFIG_CC_VERSION_TEXT="clang version [0-9.]+ \(' + re.escape(repo) + r' [0-9a-f]{40}\)"$',
        f'CONFIG_CC_VERSION_TEXT="clang version {version} ({repo} {revision})"')
    for tool in ('CLANG', 'AS', 'LLD'):
        key = f'CONFIG_{tool}_VERSION='
        config = publisher.replace_once(config, '^' + key + '[0-9]+$', key + str(kernel_version_code(version)))
    return config


def llvm_package_revisions(root, config):
    # The kernel embeds the compiler identity, musl keeps .comment and OpenSSL
    # ships compiler.txt. A different LLVM release changes all three payloads.
    files = {}
    revisions = {}
    for package in ('kernel', 'kmod', 'musl', 'openssl3'):
        path = f'firmware/alpine/packages/nanokvm-{package}/APKBUILD'
        recipe = (root / path).read_text()
        revisions[package] = apk_revision(recipe, path)
        files[path] = publisher.replace_once(recipe, r'^pkgrel=[0-9]+$', f'pkgrel={revisions[package] + 1}')
    if revisions['kernel'] != revisions['kmod']:
        raise ValueError('Kernel and module revisions disagree')

    # An initramfs-only package update can leave the module directory at an older
    # revision. Check both kernel profiles and build.sh against the actual suffix.
    suffixes = re.findall(r'^CONFIG_LOCALVERSION="-nanokvm-os-r([0-9]+)"$', config, re.MULTILINE)
    if len(suffixes) != 1 or int(suffixes[0]) > revisions['kernel']:
        raise ValueError('Expected one kernel release revision no newer than its APK')
    old = '-nanokvm-os-r' + suffixes[0]
    new = '-nanokvm-os-r' + str(revisions['kernel'] + 1)
    files['soc/sg2002/kernel/config'] = publisher.replace_once(
        config, f'^CONFIG_LOCALVERSION="{old}"$', f'CONFIG_LOCALVERSION="{new}"')
    path = 'soc/sg2002/kernel/config-debug.fragment'
    files[path] = publisher.replace_once((root / path).read_text(),
                                         f'^CONFIG_LOCALVERSION="{old}-debug"$', f'CONFIG_LOCALVERSION="{new}-debug"')
    path = 'platform/build.sh'
    build = (root / path).read_text()
    releases = re.findall(r'^release=([0-9.]+)' + old + '$', build, re.MULTILINE)
    if len(releases) != 1:
        raise ValueError('Kernel release does not match CONFIG_LOCALVERSION')
    current, latest = releases[0] + old, releases[0] + new
    files[path] = publisher.replace_once(build, '^release=' + re.escape(current) + '$', 'release=' + latest)
    path = 'platform/README.md'
    readme = (root / path).read_text()
    updated = re.sub(re.escape(current) + r'(?![0-9])', latest, readme)
    if updated != readme:
        files[path] = updated
    return files


def llvm_changes(source, result, root=ROOT):
    """Pin the C906 backend and its matching LLVM release in a single proposal."""
    text = (root / LLVM_FETCH).read_text()
    commit = git_target(source, result)
    if not re.fullmatch(r'[0-9a-f]{40}', commit):
        raise ValueError('Unexpected commit ' + commit)
    if re.findall(r'^backend=([0-9a-f]{40})$', text, re.MULTILINE) != [result['current']]:
        raise ValueError('Expected a single backend=' + result['current'] + ' in ' + LLVM_FETCH)
    url = 'https://codeload.github.com/' + source['repo'] + '/tar.gz/' + commit
    get = re.compile(r'(^get "backend-\$backend\.tar\.gz" "https://codeload\.github\.com/' + re.escape(source['repo'])
                     + r'/tar\.gz/\$backend" \\\n\s+)[0-9a-f]{64}$', re.MULTILINE)
    if len(get.findall(text)) != 1:
        raise ValueError('Expected a single backend archive download in ' + LLVM_FETCH)
    checksum = archive_hash(url)
    text = get.sub(lambda m: m[1] + checksum, text)
    text = re.sub(r'^backend=[0-9a-f]{40}$', 'backend=' + commit, text, flags=re.MULTILINE)
    fetch = upstream.request(f"https://raw.githubusercontent.com/{source['repo']}/{commit}/build/fetch")
    version, archives, lock = release_pins(fetch)
    tag = 'llvmorg-' + version
    release = upstream.github('repos/llvm/llvm-project/releases/tags/' + tag)
    if release['tag_name'] != tag or release['draft'] or release['prerelease']:
        raise ValueError('Expected a stable LLVM release for ' + tag)
    assets = {asset['name']: asset.get('digest') for asset in release['assets']}
    for archive, digest in archives.items():
        if assets.get(archive) != 'sha256:' + digest:
            raise ValueError('Missing or mismatched LLVM release digest for ' + archive)
    files = {LLVM_FETCH: text}
    release_path = 'platform/llvm/release'
    if (root / release_path).read_text() != lock:
        files[release_path] = lock
    # The SDK's clang --version embeds the commit behind the annotated release tag.
    revision = upstream.github('repos/llvm/llvm-project/commits?sha=' + tag + '&per_page=1')[0]['sha']
    config_path = 'soc/sg2002/kernel/config'
    config = (root / config_path).read_text()
    updated = llvm_kernel_config(config, version, revision)
    if updated != config:
        files.update(llvm_package_revisions(root, updated))
    for path in sorted(root.glob('soc/*/kernel/config')):
        name = str(path.relative_to(root))
        if name == config_path:
            continue  # with its packages, above
        config = path.read_text()
        updated = llvm_kernel_config(config, version, revision)
        if updated != config:
            files[name] = updated
    return files, dict(commit=commit, archive=url, sha256=checksum, llvm_version=version, llvm_commit=revision)


def pin_changes(source, result, root=ROOT):
    if source['pull_request']['mode'] == 'apkbuild-pin':
        return apkbuild_changes(source, result, root)
    if source['pull_request']['mode'] == 'llvm-pin':
        return llvm_changes(source, result, root)
    name = source['lock_entry']
    # The lock that pins it: the shared one or the SoC one.
    lock_path, = [p for p in ('platform/sources.lock', 'soc/sg2002/sources.lock', 'soc/ax630c/sources.lock')
                  if re.search(r'^' + re.escape(name) + r'[ \t]', (root / p).read_text(), re.MULTILINE)]
    original = (root / lock_path).read_text()
    matches = re.findall(r'^' + re.escape(name) + r'[ \t]+(.+)$', original, re.MULTILINE)
    if len(matches) != 1:
        raise ValueError('Expected a single source-lock entry: ' + name)
    fields = matches[0].split()
    old_url, old_pin = fields[:2]
    files = {}
    evidence = {}
    manifest_path = 'firmware/sources.json'
    manifest_text = (root / manifest_path).read_text()
    if source['pull_request']['mode'] == 'git-pin':
        commit = git_target(source, result)
        paths = dict(field.split('=', 1) for field in fields[2:])
        if not paths:
            raise ValueError('Missing locked Git paths')
        objects = git_paths(source['repo'], commit, paths)
        if source.get('submodules'):
            objects['.'] = archive_tree(source['repo'], objects['.'])
        if objects == paths and source['kind'] == 'github-commit':
            return {}, {'unchanged_paths': True}
        replacement = ' '.join([name, old_url, commit, *[p + '=' + sha for p, sha in objects.items()]])
        manifest_text = manifest_text.replace(old_pin, commit)
        if source['name'] == 'json_c':
            manifest = json.loads(manifest_text)
            manifest['json_c']['version'] = result['latest']
            manifest_text = json.dumps(manifest, indent=2) + '\n'
        evidence = dict(commit=commit, objects=objects)
    else:
        current, latest = result['current'], result['latest']
        if current not in old_url:
            raise ValueError('Archive version is not present in its URL')
        url = old_url.replace(current, latest)
        checksum = archive_hash(url)
        replacement = ' '.join([name, url, checksum])
        manifest = json.loads(manifest_text)
        for entry in manifest.values():
            if isinstance(entry, dict) and entry.get('url') == old_url:
                entry.update(url=url, sha256=checksum)
                if 'version' in entry:
                    entry['version'] = latest
        manifest_text = json.dumps(manifest, indent=2) + '\n'
        # Update archive/extraction names, not arbitrary numeric text.
        old_archive = urllib.parse.urlparse(old_url).path.rsplit('/', 1)[1]
        new_archive = urllib.parse.urlparse(url).path.rsplit('/', 1)[1]
        label = {'u-boot': 'U-Boot', 'buildroot': 'Buildroot'}.get(name)
        # The build driver and the SoC's build steps both name archives.
        for build_path in ('platform/build.sh', 'soc/sg2002/build-steps.sh'):
            build = (root / build_path).read_text()
            for suffix in ('.tar.gz', '.tar.xz', '.tar.bz2', '.tgz'):
                if old_archive.endswith(suffix):
                    # The stem also matches the archive. Replace it once: the old
                    # version may prefix the new one (2026.08 -> 2026.08.1).
                    build = build.replace(old_archive[:-len(suffix)], new_archive[:-len(suffix)])
                    break
            else:
                build = build.replace(old_archive, new_archive)
            if name == 'u-boot':
                build = build.replace('u-boot-' + current, 'u-boot-' + latest)
            if label:
                build = build.replace(label + ' ' + current, label + ' ' + latest)
            if build != (root / build_path).read_text():
                files[build_path] = build
        # The LLVM build steps name the archive themselves (soc/sg2002/llvm/compat, f2fs, hostfs).
        old_stem = re.sub(r'\.(tar\.(gz|xz|bz2)|tgz)$', '', old_archive)
        new_stem = re.sub(r'\.(tar\.(gz|xz|bz2)|tgz)$', '', new_archive)
        # A path below the unpacked directory, or the directory at the end of one.
        directory = re.compile(re.escape(old_stem) + '(?=[/"])')
        for step in sorted((root / 'soc/sg2002/llvm').iterdir()):
            if not step.is_file():
                continue
            text = step.read_text(errors='surrogateescape')
            if old_archive not in text and not directory.search(text):
                continue
            updated = text.replace(old_stem, new_stem)
            if updated != text:
                files[str(step.relative_to(root))] = updated
        # The component tables name what they keep of it.
        for path in ('platform/components.toml', 'soc/sg2002/components.toml', 'soc/ax630c/components.toml'):
            text = (root / path).read_text()
            updated = directory.sub(new_stem, text)
            if updated != text:
                files[path] = updated
        if label:
            for path in ('README.md', 'platform/README.md'):
                text = (root / path).read_text()
                updated = text.replace(label + ' ' + current, label + ' ' + latest)
                if text != updated:
                    files[path] = updated
        if name == 'openssl':
            # The package revision starts at zero for each upstream release. Virtual packages keep their alias revision.
            path = 'firmware/alpine/packages/nanokvm-openssl3/APKBUILD'
            text = (root / path).read_text()
            provides = re.findall(r'^provides="([^"\n]*)"$', text, re.MULTILINE)
            if len(provides) != 1:
                raise ValueError('Expected one provides assignment in ' + path)
            text = publisher.replace_once(text, r'^pkgrel=[0-9]+$', 'pkgrel=0')
            entries = provides[0].split()
            for package in ('openssl', 'openssl3', 'libcrypto3', 'libssl3', 'cmd:openssl'):
                matches = [i for i, entry in enumerate(entries) if entry.partition('=')[0] == package]
                if len(matches) != 1:
                    raise ValueError('Expected one provider for ' + package + ' in ' + path)
                i = matches[0]
                version = entries[i].partition('=')[2]
                if not re.fullmatch(re.escape(current) + r'-r[0-9]+', version):
                    raise ValueError('Unexpected provider version for ' + package + ': ' + version)
                entries[i] = package + '=' + latest + version[len(current):]
            files[path] = publisher.replace_once(text, r'^provides="[^"\n]*"$',
                                                'provides="' + ' '.join(entries) + '"')
            for path in ('README.md', 'platform/README.md', 'firmware/alpine/packages/README.md',
                         'docs/COMPONENT-BUILD-PROFILES.md'):
                text = (root / path).read_text()
                files[path] = publisher.replace_once(text, re.escape('OpenSSL ' + current + ' LTS'),
                                                     'OpenSSL ' + latest + ' LTS')
        evidence = dict(archive=url, sha256=checksum)
    files[lock_path] = re.sub(r'^' + re.escape(name) + r'[ \t]+.+$', lambda _: replacement,
                              original, flags=re.MULTILINE)
    if source.get('submodules'):
        files[lock_path], evidence['submodules'] = pin_submodules(source, evidence['commit'], files[lock_path])
    if name == 'opensbi':
        files[lock_path] = re.sub(r'^# Official stable release .*$', '# OpenSBI candidate; qualification is tracked in the draft PR.',
                                  files[lock_path], flags=re.MULTILINE)
    if manifest_text != (root / manifest_path).read_text():
        files[manifest_path] = manifest_text
    return files, evidence


def proposal(source, result, root=ROOT):
    policy = source['pull_request']
    identifier = policy['id']
    key = result.get('candidate_key', result['latest'])
    files, evidence = {}, {}
    error = None
    if policy['mode'] != 'review' and result['status'] != 'review branch divergence':
        try:
            files, evidence = pin_changes(source, result, root)
            if evidence.get('unchanged_paths'):
                return None
        except Exception as exc:
            # Discovery still produces a visible review request if preparation
            # needs human integration. Never emit a half-rewritten lock file.
            files = {}
            error = str(exc)
    record = dict(component=source['name'], current=result['current'], candidate=result['latest'],
                  candidate_key=key, status='pending-review', upstream=result['link'],
                  source_path=result['path'], strategy=policy['mode'], evidence=evidence)
    if result.get('reference'):
        record['evidence']['reference'] = result['reference']
    if result.get('upstream_commit'):
        record['upstream_commit'] = result['upstream_commit']
    if error:
        record['preparation_error'] = error
    path = '.github/upstream-candidates/' + identifier + '.json'
    # A merged review record acknowledges this candidate without pretending the
    # runtime/source pin changed. Closed PRs are also checked by the publisher.
    if (root / path).exists():
        old = json.loads((root / path).read_text())
        if old.get('candidate_key') == key:
            return None
    record['pin_files_updated'] = sorted(files)
    files[path] = json.dumps(record, indent=2) + '\n'
    action = 'update' if record['pin_files_updated'] else 'review'
    title = action + ': ' + source['name'] + ' upstream ' + result['latest']
    body = f"""Upstream candidate for **{source['name']}**: {result['current']} → {result['latest']}.

[Upstream release / comparison]({result['link']})

"""
    if evidence.get('submodules'):
        body += 'Submodule | Current | Release pin\n---|---|---\n'
        for name, pin in evidence['submodules'].items():
            body += f"{name} | `{pin['previous'][:12]}` | `{pin['commit'][:12]}`\n"
        body += '\n'
    if record['pin_files_updated']:
        body += 'This draft updates source pins and records verified archive bytes or selected Git object IDs. Related local patches and build outputs still require qualification.\n\n'
    else:
        body += 'This notification PR records a candidate for manual integration; it does not change the active dependency. Merging the record only acknowledges the notification. Rebase or port local changes before updating the active pin.\n\n'
    if error:
        body += '**Automatic pin preparation needs attention:** ' + error + '\n\n'
    if result.get('detail'):
        body += result['detail'] + '\n\n'
    if policy.get('note'):
        body += policy['note'] + '\n\n'
    body += """Before marking ready:
- Review the upstream changes and preserve NanoKVM patches, generated code and protocol compatibility.
- Update remaining version guards, companion metadata, source hashes and configuration as needed.
- Run relevant tests and rebuild affected outputs. Qualify hardware changes on a device.
- Check the Release build comment for the outputs this PR changes, and qualify them.

No automatic merge or device installation is enabled. For GITHUB_TOKEN-created PRs, select Approve workflows to run if GitHub requires it.
"""
    return dict(latest=result['latest'], branch=branch_for(identifier, key), title=title,
                body=body, files=files, preparation_error=error)


def channel_changed(source, result):
    # Floating inputs have no local version pin. Suppress the initial snapshot,
    # then use the normal per-version PR history for subsequent releases.
    return (source['kind'] in ('github-channel', 'pypi-channel')
            and result['status'] == 'repository-managed'
            and result['latest'] != source['pull_request']['baseline'])


def open_proposals(identifier, pulls):
    """The open PRs for any version of a component that is released too often for a PR each."""
    owner = publisher.REPOSITORY.split('/')[0]
    name = re.compile(r'[^/]+/upstream-' + re.escape(identifier) + r'-[0-9a-f]{16}')
    return [p for p in pulls if p['state'] == 'open' and name.fullmatch(p['head']['ref'])
            and p['head']['label'] == owner + ':' + p['head']['ref']]


def collect(root=ROOT, cadence='all'):
    sources = upstream.select_sources(policies(root), cadence)
    with ThreadPoolExecutor(max_workers=4) as workers:
        results = list(workers.map(lambda source: upstream.check(source, root), sources))
    return list(zip(sources, results))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--publish', action='store_true')
    parser.add_argument('--cadence', choices=('all', 'daily', 'quarterly'), default='all')
    parser.add_argument('--base', choices=('main',), default='main', help='Target branch for proposals')
    parser.add_argument('--output', type=Path, help='save candidate/error summary as JSON')
    args = parser.parse_args()
    summary = []
    failures = []
    pulls = publisher.pull_requests(args.base) if args.publish else []
    for source, result in collect(cadence=args.cadence):
        status = result['status']
        item = dict(name=source['name'], status=status, current=result['current'], latest=result['latest'])
        try:
            if status == 'error':
                raise ValueError(result.get('detail', 'Upstream check failed'))
            if status in CHANGED or channel_changed(source, result):
                key = result.get('candidate_key', result['latest'])
                branch = branch_for(source['pull_request']['id'], key)
                existing = publisher.proposed(branch, pulls) or (
                    source['pull_request'].get('one_open') and open_proposals(source['pull_request']['id'], pulls))
                if existing:
                    item['pr'] = existing[0]['html_url']
                    item['status'] = 'already proposed'
                else:
                    plan = proposal(source, result)
                    if plan:
                        plan['branch'] = branch
                        item['branch'] = branch
                        item['files'] = sorted(plan['files'])
                        item['status'] = 'proposal'
                        if args.publish:
                            item['pr'] = publisher.publish(plan, base_branch=args.base)
                        if plan.get('preparation_error'):
                            raise ValueError(plan['preparation_error'])
                    else:
                        item['status'] = 'already acknowledged or selected paths unchanged'
        except Exception as exc:
            item['error'] = str(exc)
            failures.append(source['name'] + ': ' + str(exc))
        summary.append(item)
        print(json.dumps(item))
    if args.output:
        args.output.write_text(json.dumps(summary, indent=2) + '\n')
    if failures:
        raise SystemExit('Incomplete upstream checks/preparation:\n' + '\n'.join(failures))


if __name__ == '__main__':
    main()
