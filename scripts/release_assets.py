"""Release storage contract shared by assembly, publication and Pages."""
import hashlib
import re
from pathlib import Path

import chips

OS_TAG = re.compile(r'v(\d+)\.(\d+)\.(\d+)(-beta(?:\.([1-9]\d*))?)?')
# 4.x has a branch and a feed of its own. Every later major is released from
# main and reaches the devices of the one before through stable and beta.
LEGACY_MAJOR = 4
STORAGE_PREFIX = 'os-packages-'
STORAGE_MARKER = re.compile(r'<!-- nanokvm-package-storage: ([^\s]+) -->')
TECHNICAL = {'APKINDEX.tar.gz', 'Packages.adb', 'packages.json', 'addons.json',
             'build-manifest.json', 'installed-packages.txt', 'installed-licenses.txt'}
# addons.json is accepted for old builds, not produced by current OS releases.
REQUIRED = TECHNICAL - {'build-manifest.json', 'addons.json'}
# The chips whose archive names them; the first one's does not.
FEEDS = [chip.feed for chip in chips.chips().values() if chip.infix]
OFFLINE_BUNDLE = re.compile(r'NanoKVM-OS-(' + OS_TAG.pattern + r')(-(?:' + '|'.join(FEEDS) + r'))?-offline\.tar')
STOCK_INSTALLER = re.compile(r'nanokvm_\d+\.\d+\.\d+\.tar\.gz')


def is_current(tag):
    """Whether a tag belongs to the line of main: any major after 4.x."""
    match = OS_TAG.fullmatch(tag)
    return bool(match and int(match[1]) > LEGACY_MAJOR)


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
    if match := re.fullmatch(r'(?:SD-)?NanoKVM-OS-(' + version + r')\.img\.zip', name):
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


def pro_installer_name(tag):
    match = OS_TAG.fullmatch(tag)
    if not is_current(tag):
        raise ValueError(f'Pro installer requires a release after 4.x: {tag}')
    # Keep historical names for offline baselines and release verification.
    if int(match[1]) >= 6:
        return f'NanoKVM-Pro-{tag}-slot-B.tar'
    number = f'.{match[5]}' if match[5] else ''
    return f'{tag[1:].split("-", 1)[0]}-pro-beta{number}.tar'


def pro_names(tag):
    """Names of the slot B installer, stock migration package and SD card image for the Pro.
    The stock updater of the Pro reads the version from the package itself."""
    return pro_installer_name(tag), f'nanokvm_pro_{tag[1:]}.tar.gz', f'SD-NanoKVM-Pro-{tag}.img.xz'


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def split(directory, version):
    """Move the flat build assets into two independently checksummed sets."""
    directory = Path(directory)
    if not OS_TAG.fullmatch(version):
        raise ValueError(f"Invalid release version: {version}")
    files = list(directory.iterdir())
    names = {f.name for f in files}
    if not REQUIRED <= names:
        raise ValueError(f'Missing package metadata: {sorted(REQUIRED - names)}')
    public, packages = [], []
    for file in files:
        if file.is_symlink() or not file.is_file():
            raise ValueError(f'Not a regular release file: {file}')
        if (image_versions(file.name) or STOCK_INSTALLER.fullmatch(file.name)
                or OFFLINE_BUNDLE.fullmatch(file.name)
                or (is_current(version) and file.name in pro_names(version))):
            public.append(file)
        elif file.name in TECHNICAL or file.name.endswith('.apk'):
            packages.append(file)
        else:
            raise ValueError(f'Unclassified release asset: {file.name}')
    installer_name = 'nanokvm_' + version.removeprefix('v').split('-', 1)[0] + '.tar.gz'
    installers = [f.name for f in public if STOCK_INSTALLER.fullmatch(f.name)]
    if installers and installers != [installer_name]:
        raise ValueError('Stock installer version differs from the release')
    for file in public:
        image = image_versions(file.name)
        if image and image[1] != version:
            raise ValueError('SD image version differs from the release')
        offline = OFFLINE_BUNDLE.fullmatch(file.name)
        if offline and (offline[1] != version or '-beta' in version):
            raise ValueError('Offline bundle requires a matching stable OS release')
    for name, group in [('public', public), ('packages', packages)]:
        target = directory / name
        target.mkdir()
        if not group:
            continue
        for file in group:
            file.rename(target / file.name)
        sums = ''.join(f'{digest(file)}  {file.name}\n' for file in sorted(target.iterdir()))
        manifest = public_checksum_name(version) if name == 'public' else 'SHA256SUMS'
        (target / manifest).write_text(sums)


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    parser.add_argument('version')
    parser.add_argument('--pro-installer', type=Path)
    parser.add_argument('--pro-migration', type=Path)
    parser.add_argument('--pro-sd', type=Path)
    args = parser.parse_args()
    for index, source in enumerate((args.pro_installer, args.pro_migration, args.pro_sd)):
        if source is None:
            continue
        if source.is_symlink() or not source.is_file() or not source.stat().st_size:
            parser.error(f'Missing or invalid Pro package: {source}')
        source.rename(args.directory / pro_names(args.version)[index])
    split(args.directory, args.version)
