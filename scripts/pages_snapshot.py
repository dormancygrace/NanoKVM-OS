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


def deployed_manifest(run, attempt):
    # Re-running just deploy reuses the artifact from the earlier assemble job.
    for number in range(attempt, 0, -1):
        name = snapshot_name(run, number)
        try:
            with urlopen(BASE + '/' + name, timeout=60) as response:
                return name, json.load(response)
        except HTTPError as error:
            if error.code != 404:
                raise
    return None, None


def restore_archive(site, archive, manifest_name, files):
    restored = {}
    docs = {}
    embedded = None
    for member in archive:
        name = member.name.removeprefix('./')
        if member.isdir():
            continue
        if not member.isfile():
            raise ValueError(f'Unexpected Pages archive member: {name}')
        if name.startswith('docs/'):
            if re.fullmatch(r'docs/package-files-[0-9]+-[0-9]+\.json', name):
                if embedded is not None or (manifest_name is not None and name != manifest_name):
                    raise ValueError(f'Unexpected embedded Pages manifest: {name}')
                embedded = json.load(archive.extractfile(member))
                if not isinstance(embedded, dict):
                    raise ValueError(f'Invalid embedded Pages manifest: {name}')
            else:
                docs[name] = hashlib.file_digest(archive.extractfile(member), 'sha256').hexdigest()
            continue
        path = output_file(site, name)
        with path.open('xb') as dst:
            shutil.copyfileobj(archive.extractfile(member), dst)
        restored[name] = checksum(path)
    if embedded is not None and restored != embedded:
        raise ValueError('Deployed artifact contents differ from the embedded package manifest')
    if files is not None and embedded != files:
        raise ValueError('Deployed artifact contents differ from the public package manifest')
    return docs


def restore(site, built_docs, run, attempt):
    site.mkdir()  # Start with a fresh tree so removed files cannot linger.
    name, files = deployed_manifest(run, attempt)
    endpoint = f'actions/runs/{run}'
    artifacts = api(endpoint + '/artifacts?name=github-pages')['artifacts']
    available = any(a['name'] == 'github-pages' and not a['expired'] for a in artifacts)
    # A later, unsuccessful rerun may have uploaded a replacement artifact.
    if available and api(endpoint)['run_attempt'] == attempt:
        print(f'Restoring github-pages from Actions run {run}', flush=True)
        with tempfile.TemporaryDirectory() as tmp:
            subprocess.run(['gh', 'run', 'download', str(run), '--name', 'github-pages', '--dir', tmp], check=True)
            with tarfile.open(Path(tmp) / 'artifact.tar', 'r:') as archive:
                old_docs = restore_archive(site, archive, name, files)
        # Always seed a manifest on the first deployment from a legacy site.
        if name is not None:
            new_docs = {'docs/' + p.relative_to(built_docs).as_posix(): checksum(p)
                        for p in built_docs.rglob('*') if p.is_file()}
            return new_docs != old_docs
    elif files is not None:
        print('Deployed artifact unavailable; restoring verified files from Pages', flush=True)
        restore_files(site, files)
    else:
        raise ValueError('No usable deployed artifact or manifest. Run APK repository on main to seed the snapshot.')
    return True


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='command', required=True)
    for command in ('restore', 'record'):
        commands.add_parser(command).add_argument('site', type=Path)
    commands.add_parser('check-baseline').add_argument('baseline', help='Pages run:attempt used for assembly')
    args = parser.parse_args()
    if args.command == 'restore':
        run, attempt = deployed_run()
        changed = restore(args.site, Path('built-docs'), run, attempt)
        if 'GITHUB_OUTPUT' in os.environ:
            with open(os.environ['GITHUB_OUTPUT'], 'a') as output:
                print('changed=' + str(changed).lower(), file=output)
                print(f'baseline={run}:{attempt}', file=output)
    elif args.command == 'check-baseline':
        run, attempt = deployed_run()
        current = f'{run}:{attempt}'
        if current != args.baseline:
            raise SystemExit(f'Pages deployment changed from {args.baseline} to {current}. '
                             'Start a new Publish documentation run to rebuild from the live site.')
    else:
        record(args.site, int(os.environ['GITHUB_RUN_ID']), int(os.environ['GITHUB_RUN_ATTEMPT']))
