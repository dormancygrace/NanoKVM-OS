"""Release storage contract shared by assembly, publication and Pages."""
import hashlib
import re
from pathlib import Path

OS_TAG = re.compile(r'v(\d+)\.(\d+)\.(\d+)(-beta(?:\.([1-9]\d*))?)?')
STORAGE_PREFIX = 'os-packages-'
STORAGE_MARKER = re.compile(r'<!-- nanokvm-package-storage: ([^\s]+) -->')
TECHNICAL = {'APKINDEX.tar.gz', 'Packages.adb', 'packages.json', 'addons.json',
             'build-manifest.json', 'installed-packages.txt', 'installed-licenses.txt'}
# addons.json is accepted for old builds, not produced by current OS releases.
REQUIRED = TECHNICAL - {'build-manifest.json', 'addons.json'}
OFFLINE_BUNDLE = re.compile(r'NanoKVM-OS-(v[0-9A-Za-z.-]+)-offline\.tar')
STOCK_INSTALLER = re.compile(r'nanokvm_\d+\.\d+\.\d+\.tar\.gz')


def newer_public_os(releases, tag, include_beta=False):
    """Return the newer public channel head, if it supersedes tag."""
    def key(value):
        match = OS_TAG.fullmatch(value)
        if match:
            return (*map(int, match.groups()[:3]), match[4] is None, int(match[5] or 0))
        return None

    target = key(tag)
    if target is None:
        raise ValueError(f'Invalid OS tag: {tag}')
    head = target
    newest = None
    for release in releases:
        if release['draft'] or (release['prerelease'] and not include_beta):
            continue
        candidate = key(release['tag_name'])
        if candidate and candidate > head and (include_beta or candidate[3]):
            head = candidate
            newest = release['tag_name']
    return newest


def image_versions(name):
    """Return (image label, OS version) for current and historical SD assets."""
    version = r'v[0-9][A-Za-z0-9.-]*'
    if match := re.fullmatch(r'NanoKVM-OS-(' + version + r')\.img\.zip', name):
        return match[1], match[1]
    if match := re.fullmatch(r'NanoKVM-OS-Image-(' + version + r')-apps-(' + version + r')\.img\.zip', name):
        return match[1], match[2]
    return None


def storage_tag(version):
    if not OS_TAG.fullmatch(version):
        raise ValueError(f'Unsupported release version: {version}')
    return STORAGE_PREFIX + version


def marker(version):
    return f'<!-- nanokvm-package-storage: {storage_tag(version)} -->'


def public_checksum_name(tag):
    return f'SHA256SUMS.{tag}'


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def split(directory):
    """Move the flat build assets into two independently checksummed sets."""
    directory = Path(directory)
    files = list(directory.iterdir())
    names = {f.name for f in files}
    if not REQUIRED <= names:
        raise ValueError(f'Missing package metadata: {sorted(REQUIRED - names)}')
    public, packages = [], []
    for file in files:
        if file.is_symlink() or not file.is_file():
            raise ValueError(f'Not a regular release file: {file}')
        if re.fullmatch(r'NanoKVM-OS-.+-source\.tar\.xz', file.name) or image_versions(
                file.name) or STOCK_INSTALLER.fullmatch(file.name) or OFFLINE_BUNDLE.fullmatch(file.name):
            public.append(file)
        elif file.name in TECHNICAL or file.name.endswith('.apk'):
            packages.append(file)
        else:
            raise ValueError(f'Unclassified release asset: {file.name}')
    if sum(f.name.endswith('-source.tar.xz') for f in public) != 1:
        raise ValueError('Expected exactly one corresponding-source archive')
    source = next(f for f in public if f.name.endswith('-source.tar.xz'))
    version = source.name.removeprefix('NanoKVM-OS-').removesuffix('-source.tar.xz')
    installer_name = 'nanokvm_' + version.removeprefix('v').split('-', 1)[0] + '.tar.gz'
    installers = [f.name for f in public if STOCK_INSTALLER.fullmatch(f.name)]
    if installers and installers != [installer_name]:
        raise ValueError('Stock installer version differs from the release source')
    for file in public:
        offline = OFFLINE_BUNDLE.fullmatch(file.name)
        if offline and (offline[1] != version or '-beta' in version):
            raise ValueError('Offline bundle requires a matching stable OS release')
    for name, group in [('public', public), ('packages', packages)]:
        target = directory / name
        target.mkdir()
        for file in group:
            file.rename(target / file.name)
        sums = ''.join(f'{digest(file)}  {file.name}\n' for file in sorted(target.iterdir()))
        (target / 'SHA256SUMS').write_text(sums)
        if name == 'public':
            (target / public_checksum_name(version)).write_text(sums)


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    split(parser.parse_args().directory)
