#!/usr/bin/env python3
"""Carry the deployed files outside docs/ into a documentation-only Pages deployment."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile
from urllib.parse import quote
from urllib.request import urlopen
from urllib.error import HTTPError

from pages_store import BASE, LIMIT


def checksum(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def snapshot_name(run, attempt):
    # A new URL for each deployment prevents a CDN cache hit on an old catalog.
    return f'docs/package-files-{run}-{attempt}.json'


def record(site, run, attempt):
    files = {}
    for path in sorted(site.rglob('*')):
        parts = path.relative_to(site).parts
        # Match upload-pages-artifact's default exclusion of hidden files.
        if parts[0] == 'docs' or any(part.startswith('.') for part in parts):
            continue
        if path.is_symlink():
            raise ValueError(f'Unexpected symlink: {path}')
        if path.is_file():
            files['/'.join(parts)] = checksum(path)
    (site / snapshot_name(run, attempt)).write_text(json.dumps(files, indent=2) + '\n')


def api(endpoint):
    repo = os.environ['GITHUB_REPOSITORY']
    return json.loads(subprocess.check_output(['gh', 'api', f'repos/{repo}/{endpoint}']))


def deployed_run():
    repo = re.escape(os.environ['GITHUB_REPOSITORY'])
    for page in range(1, 10000):
        deployments = api(f'deployments?environment=github-pages&per_page=100&page={page}')
        if not deployments:
            break
        for deployment in deployments:
            statuses = api(f'deployments/{deployment["id"]}/statuses')
            success = next((s for s in statuses if s['state'] == 'success'), None)
            if success:
                match = re.fullmatch(rf'https://github\.com/{repo}/actions/runs/(\d+)/job/(\d+)', success['log_url'])
                if not match:
                    raise ValueError('Cannot identify the successful Pages deployment job')
                job = api(f'actions/jobs/{match[2]}')
                if job['run_id'] != int(match[1]):
                    raise ValueError('Pages deployment and job refer to different runs')
                return job['run_id'], job['run_attempt']
    raise ValueError('No successful Pages deployment to preserve')


def output_file(site, name):
    parts = name.split('/')
    if parts[0] == 'docs' or any(not part or part.startswith('.') for part in parts):
        raise ValueError(f'Unexpected package path: {name!r}')
    path = site.joinpath(*parts)
    path.parent.mkdir(parents=True, exist_ok=True)
    return path


def restore_files(site, files):
    seen = {}
    total = 0
    for name, digest in files.items():
        if not re.fullmatch('[0-9a-f]{64}', digest):
            raise ValueError(f'Invalid digest for {name}')
        path = output_file(site, name)
        if digest in seen:
            shutil.copyfile(seen[digest], path)
        else:
            url = BASE + '/' + quote(name) + '?sha256=' + digest
            subprocess.run(['curl', '--fail', '--silent', '--show-error', '--location',
                            '--retry', '3', '--output', path, url], check=True)
            if checksum(path) != digest:
                raise ValueError(f'Published bytes differ from deployment manifest: {name}')
            seen[digest] = path
        total += path.stat().st_size
        if total > LIMIT:
            raise ValueError('Package snapshot exceeds the Pages site limit')


def bootstrap(site, run, attempt):
    # Deployments before this workflow have no file manifest. Use only the
    # artifact from the deployed run; never substitute another successful build.
    if api(f'actions/runs/{run}')['run_attempt'] != attempt:
        raise ValueError('Previous run was retried. Seed the snapshot with the APK repository workflow.')
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(['gh', 'run', 'download', str(run), '--name', 'github-pages', '--dir', tmp], check=True)
        with tarfile.open(Path(tmp) / 'artifact.tar', 'r:') as archive:
            for member in archive:
                name = member.name.removeprefix('./')
                if member.isdir() or name.startswith('docs/'):
                    continue
                if not member.isfile():
                    raise ValueError(f'Unexpected Pages archive member: {name}')
                with output_file(site, name).open('xb') as dst:
                    shutil.copyfileobj(archive.extractfile(member), dst)


def restore(site):
    site.mkdir()  # Start with a fresh tree so removed files cannot linger.
    run, attempt = deployed_run()
    url = BASE + '/' + snapshot_name(run, attempt)
    try:
        with urlopen(url, timeout=60) as response:
            files = json.load(response)
    except HTTPError as error:
        if error.code != 404:
            raise
        print(f'No snapshot manifest at {url}; restoring the deployed Pages artifact.', flush=True)
        bootstrap(site, run, attempt)
    else:
        restore_files(site, files)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('command', choices=('restore', 'record'))
    parser.add_argument('site', type=Path)
    args = parser.parse_args()
    if args.command == 'restore':
        restore(args.site)
    else:
        record(args.site, int(os.environ['GITHUB_RUN_ID']), int(os.environ['GITHUB_RUN_ATTEMPT']))
