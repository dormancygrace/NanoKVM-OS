#!/usr/bin/env python3
"""Build the components of a firmware and rebuild only those whose inputs changed.

  components.py TABLE keys [--relative] [NAME...]
                                               "NAME KEY" lines; relative: without this checkout's directories, to
                                               compare two checkouts
  components.py TABLE plan [--for USE] [--have NAME,...]
                                               JSON: what to build, what to take from the cache
  components.py TABLE build [--for USE] [--whole NAME,...] OUTPUT
                                               build what the cache lacks and lay the results out in OUTPUT; whole:
                                               build these in any case and keep their sources and build trees too

TABLE (soc/*/components.toml, described in platform/README.md) declares each component's inputs. The key of a
component is a hash of exactly those inputs, and the build shows it nothing else: its steps run in a mount namespace
where the repository holds only the declared files and pins, and OUTPUT only the results of the declared needs. An
input missing from the table fails the build instead of leaving a stale result in the cache.

COMPONENT_CACHE is the directory of finished components, one FIRMWARE-NAME-KEY.tar.zst each (none: build everything).
Needs unprivileged user namespaces with overlayfs (Linux 5.11), GNU tar and zstd.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time
import tomllib

REPO = Path(__file__).resolve().parents[1]
# Part of every key: raise it when a change here alters what a component's steps see or what is kept of them.
FORMAT = 2
# What a step inherits. Any other variable that changes a result is declared in the table (env).
ENVIRONMENT = ('HOME', 'PATH', 'USER', 'JOBS', 'LLVM_ROOT', 'C906_ROOT', 'NK_DOWNLOADS', 'NK_GIT_DOWNLOADS',
               'NANOKVM_PNPM_STORE', 'CARGO_HOME', 'RUSTUP_HOME', 'HTTP_PROXY', 'HTTPS_PROXY', 'NO_PROXY',
               'http_proxy', 'https_proxy', 'no_proxy', 'SSL_CERT_FILE', 'SSL_CERT_DIR', 'CURL_CA_BUNDLE',
               'NODE_EXTRA_CA_CERTS')
FIELDS = {'steps', 'run', 'needs', 'files', 'where', 'lines', 'pins', 'locked', 'env', 'env_files', 'version', 'keep', 'drop', 'for',
          'external', 'portable', 'checked', 'at'}
WARNINGS = 'soc/sg2002/llvm/check-warnings.py'


def fail(message):
    sys.exit(f'components: {message}')


def digest(data):
    return hashlib.sha256(data).hexdigest()


def matches(path, patterns):
    """Shell patterns of whole paths; ** also matches slashes."""
    for pattern in patterns:
        parts = re.split(r'(\*\*/|\*\*|\*)', pattern)
        regex = ''.join({'**/': '(?:.*/)?', '**': '.*', '*': '[^/]*'}.get(part) or re.escape(part) for part in parts)
        if re.fullmatch(regex, str(path)):
            return True
    return False


class Table:
    def __init__(self, path):
        data = tomllib.loads(path.read_text())
        options = data.pop('table')
        self.locks = options['locks']
        self.skeleton = options.get('skeleton')
        self.path = options.get('path', [])
        self.step = options.get('step')
        self.components = {}
        self.owners = {}
        for name, component in data.items():
            self.add(name, component, path)
        # Components several firmwares share, below a directory of this one's OUTPUT.
        for shared, at in options.get('include', {}).items():
            for name, component in tomllib.loads((REPO / shared).read_text()).items():
                self.add(name, component | {'at': at, 'portable': True}, Path(shared))
        self.order = []
        for name in self.components:
            self.visit(name, ())
        self.functions = self.variables = None
        self.cached_keys = {}
        self.relative = False

    def add(self, name, component, path):
        unknown = component.keys() - FIELDS
        if unknown or name in self.components:
            fail(f'{name}: unknown field or second definition: {sorted(unknown)}')
        self.components[name] = component
        # Two firmwares have a component of the same name; a shared one has the same results in both.
        self.owners[name] = path.resolve().parent.name

    def visit(self, name, above):
        if name in above or name not in self.components:
            fail(f'{name}: unknown component or a cycle: {" -> ".join((*above, name))}')
        if name not in self.order:
            for need in self.components[name].get('needs', []):
                self.visit(need, (*above, name))
            self.order.append(name)

    def listed(self, name, specs):
        if not specs:
            return set()
        # --error-unmatch: a declaration that matches nothing is a typo or a removed file.
        result = subprocess.run(['git', 'ls-files', '-z', '-co', '--exclude-standard', '--error-unmatch', '--', *specs],
                                cwd=REPO, capture_output=True, text=True)
        if result.returncode:
            fail(f'{name}: {result.stderr.strip()}')
        return {path for path in result.stdout.split('\0') if path and os.path.lexists(REPO / path)}

    def files(self, name):
        """The declared files with their content: path -> (mode, bytes)."""
        component = self.components[name]
        specs = list(component.get('files', []))
        if 'steps' in component:
            specs += self.step['files'] + [f'{self.step["directory"]}/{step}' for step in component['steps']]
        # Whole files, of those a pattern finds only the ones with a matching line.
        for spec, pattern in component.get('where', {}).items():
            found = [path for path in self.listed(name, [spec]) if re.search(pattern, (REPO / path).read_text(), re.M)]
            if not found:
                fail(f'{name}: no {spec} has a line that matches {pattern}')
            specs += found
        # Not Git's own exclusion: it drops everything when all pathspecs share a directory (Git 2.43).
        excluded = [spec.removeprefix(':(exclude)') for spec in specs if spec.startswith(':(exclude)')]
        paths = self.listed(name, [spec for spec in specs if not spec.startswith(':(exclude)')])
        paths = {path for path in paths - self.listed(name, excluded) if not path.endswith('.md')}
        result = {}
        for path in sorted(paths):
            file = REPO / path
            if file.is_symlink():
                result[path] = ('link', os.readlink(file).encode())
            else:
                result[path] = ('exec' if file.stat().st_mode & 0o100 else 'file', file.read_bytes())
        for path, pattern in component.get('lines', {}).items():
            lines = [line for line in (REPO / path).read_text().splitlines(True) if re.search(pattern, line)]
            if not lines:
                fail(f'{name}: no line of {path} matches {pattern}')
            result[path] = ('file', ''.join(lines).encode())
        wanted = set(component.get('pins', []) + component.get('locked', []))
        for lock in self.locks:
            rows = [line for line in (REPO / lock).read_text().splitlines(True) if line.split(None, 1)[:1]
                    and line.split(None, 1)[0] in wanted]
            wanted -= {row.split(None, 1)[0] for row in rows}
            result[lock] = ('file', result.get(lock, ('', b''))[1] + ''.join(rows).encode())
        # A file of the checkout that the environment names is visible like a declared one.
        for file in self.named_files(name).values():
            if file.is_relative_to(REPO) and file.is_file():
                result[str(file.relative_to(REPO))] = ('file', file.read_bytes())
        if wanted:
            fail(f'{name}: not pinned: {sorted(wanted)}')
        return result

    def named_files(self, name):
        return {variable: (REPO / os.environ[variable]).resolve()
                for variable in self.components[name].get('env_files', [])
                if os.environ.get(variable)}

    def checks(self, name):
        """The programs that judge the logs of a component. They run outside its view."""
        component = self.components[name]
        checks = self.step['checks'] if self.step and 'steps' in component else []
        return checks + [WARNINGS] * bool(component.get('checked'))

    def load_functions(self):
        """The functions and settings of platform/build.sh, as Bash prints them."""
        if self.functions is not None:
            return
        text = subprocess.run(['bash', 'platform/build.sh', '-o', '/nonexistent', 'component-functions'], cwd=REPO,
                              env=os.environ | {'NANOKVM_KERNEL_PROFILE': os.environ.get('NANOKVM_KERNEL_PROFILE') or 'release'},
                              check=True, capture_output=True, text=True).stdout
        self.functions = {match[1]: match[0] for match in re.finditer(r'^([\w-]+) \(\) \n.*?^[})]$\n', text, re.M | re.S)}
        self.variables = {match[2]: match[0] for match in re.finditer(r'^declare -(\S+) (\w+)=.*\n', text, re.M)}

    def shell(self, name, files):
        """The functions of platform/build.sh the component's scripts call, with those they call in turn."""
        self.load_functions()
        component = self.components[name]
        scripts = [content.decode(errors='replace') for path, (mode, content) in files.items()
                   if content.startswith(b'#!/bin/bash') or content.startswith(b'#!/usr/bin/env bash') or
                   path.endswith('.sh') or path.startswith(f'{self.step["directory"]}/' if self.step else '\0')]
        text = re.sub(r'^\s*#.*', '', '\n'.join([component.get('run', ''), *scripts]), flags=re.M)
        own = set(re.findall(r'^\s*([\w-]+)\s*(?:\(\)|=)', text, re.M))
        # A name at the start of a command. A call this misses fails the build: the function is not there.
        command = re.compile(r'(?:^|[;&|(){}`!]|\b(?:if|then|else|elif|do|while|until|component\.sh \S+)\s)\s*(' +
                             '|'.join(map(re.escape, self.functions)) + r')(?=[\s;)]|$)', re.M)
        used, todo = set(), [text]
        while todo:
            for match in command.finditer(todo.pop()):
                if match[1] not in used | own:
                    used.add(match[1])
                    todo.append(self.functions[match[1]])
        text += ''.join(self.functions[function] for function in used)
        variables = [value for variable, value in sorted(self.variables.items())
                     if variable not in own and re.search(r'\$\{?#?' + variable + r'\b', text)]
        return ''.join(variables) + ''.join(self.functions[function] for function in sorted(used))

    def command(self, name, output):
        component = self.components[name]
        if 'steps' in component:
            return f'{self.step["run"]} {" ".join(component["steps"])}'
        return component.get('run', '').replace('{out}', str(output))

    def key(self, name, output):
        if name in self.cached_keys:
            return self.cached_keys[name]
        component = self.components[name]
        files = self.files(name)
        inputs = {
            'format': FORMAT, 'name': name, 'needs': [self.key(need, output) for need in component.get('needs', [])],
            'files': {path: (mode, digest(content)) for path, (mode, content) in files.items()
                      if content or path not in self.locks},
            'env': {variable: os.environ.get(variable, '') for variable in component.get('env', [])},
            'keep': component.get('keep'), 'drop': component.get('drop'),
        }
        # A result in the cache has passed these checks. Others have to judge it again, with all its logs.
        if checks := self.checks(name):
            inputs['checks'] = {path: digest((REPO / path).read_bytes()) for path in checks}
        # A missing file has a meaning of its own: PGO_PROFILE then selects a build without a profile.
        if named := self.named_files(name):
            inputs['env_files'] = {variable: [str(file), digest(file.read_bytes()) if file.is_file() else None]
                                   for variable, file in named.items()}
        if not component.get('external'):
            # The distribution release stands for its tools (Bison, CMake, dtc): it only gets fixes for them.
            release = dict(re.findall(r'^(ID|VERSION_ID)="?([^"\n]*)', Path('/etc/os-release').read_text(), re.M))
            inputs['host'] = [release, os.uname().machine]
            inputs['run'] = self.command(name, Path('OUTPUT'))
            inputs['functions'] = self.shell(name, files)
        if not self.relative and not component.get('portable') and not component.get('external'):
            # Generated makefiles, libtool archives and links in the results hold these paths.
            inputs['paths'] = [str(REPO), str(output), os.environ.get('LLVM_ROOT'), os.environ.get('C906_ROOT')]
        if 'version' in component:
            inputs['version'] = subprocess.run(['bash', '-euo', 'pipefail', '-c', component['version']], cwd=REPO,
                                               env=self.environment(name, output, output.with_name(output.name + '.parts') / 'skeleton'),
                                               stdin=subprocess.DEVNULL, check=True, stdout=subprocess.PIPE, text=True).stdout
        result = self.cached_keys[name] = digest(json.dumps(inputs, sort_keys=True).encode())
        return result

    def environment(self, name, output, base):
        component = self.components[name]
        env = {variable: os.environ[variable] for variable in (*ENVIRONMENT, *component.get('env', []))
               if variable in os.environ}
        env.update({variable: str(file) for variable, file in self.named_files(name).items()})
        # Only what a component declares that it needs: without a compiler among the needs it gets none.
        if not self.external(name):
            env.pop('LLVM_ROOT', None)
            env.pop('C906_ROOT', None)
        directories = env | {'base': str(base)}
        path = [part.format(**directories) for part in self.path if re.match(r'\{(\w+)', part)[1] in directories]
        env['PATH'] = ':'.join([*path, env.get('PATH', '/usr/bin:/bin')])
        return env | {'NK_OUT': str(output), 'NK_LOCKS': ' '.join(self.locks)}

    def external(self, name):
        return [need for need in self.components[name].get('needs', []) if self.components[need].get('external')]

    def plan(self, use, have):
        """What to build and what to restore for the results of USE. Nothing else is needed on this machine."""
        build, restore, external = set(), set(), set()
        todo = [name for name in self.order if not self.components[name].get('external') and
                (use == 'all' or use in self.components[name].get('for', []))]
        while todo:
            name = todo.pop()
            if self.components[name].get('external'):
                external.add(name)
            elif name in have:
                restore.add(name)
            elif name not in build:
                build.add(name)
                todo += self.components[name].get('needs', [])
        return {kind: [name for name in self.order if name in names]
                for kind, names in (('build', build), ('restore', restore), ('external', external))}


class Build:
    def __init__(self, table, output):
        self.table = table
        self.output = output
        self.parts = output.with_name(output.name + '.parts')
        cache = os.environ.get('COMPONENT_CACHE')
        self.cache = Path(cache).resolve() if cache else None
        self.whole = set()

    def file(self, name):
        return f'{self.table.owners[name]}-{name}-{self.table.key(name, self.output)}.tar.zst'

    def archive(self, name):
        return self.cache / self.file(name)

    def available(self):
        if not self.cache:
            return set()
        return {name for name in self.table.order if name not in self.whole and self.archive(name).is_file()}

    def prepare(self):
        """The directories and host tools every component finds in OUTPUT."""
        base = self.parts / 'skeleton'
        # Of an earlier run, which can have had other inputs.
        if base.exists():
            remove(base)
        base.mkdir(parents=True)
        if self.table.skeleton:
            # Standard output is for the answer of plan and keys.
            subprocess.run([*self.table.skeleton.split(), str(base)], cwd=REPO, check=True, stdout=sys.stderr)

    def restore(self, name):
        target = self.parts / name
        target.mkdir()
        at = target / self.table.components[name].get('at', '')
        at.mkdir(parents=True, exist_ok=True)
        subprocess.run(['tar', '--zstd', '-xf', self.archive(name), '-C', at], check=True)

    def view(self, name, external):
        """The repository as the component may see it, with mount points for what lies inside the checkout."""
        view = self.parts / f'{name}.view'
        shutil.rmtree(view, ignore_errors=True)
        view.mkdir()
        files = self.table.files(name)
        for path, (mode, content) in files.items():
            file = view / path
            file.parent.mkdir(parents=True, exist_ok=True)
            if mode == 'link':
                file.symlink_to(content.decode())
            else:
                file.write_bytes(content)
                file.chmod(0o755 if mode == 'exec' else 0o644)
        (view / 'platform').mkdir(exist_ok=True)
        (view / 'platform/component-functions').write_text(self.table.shell(name, files))
        for directory in external:
            if directory.is_relative_to(REPO):
                (view / directory.relative_to(REPO)).mkdir(parents=True, exist_ok=True)
        return view

    def build(self, name):
        table, component = self.table, self.table.components[name]
        upper, work, merged = (self.parts / f'{name}{suffix}' for suffix in ('.part', '.work', '.merged'))
        for directory in (upper, work, merged):
            if directory.exists():
                remove(directory)
            directory.mkdir()
        env = table.environment(name, self.output, self.output)
        env['NK_FUNCTIONS'] = str(REPO / 'platform/component-functions')
        if component.get('pins'):
            downloads = Path(env['NK_GIT_DOWNLOADS'])
            downloads.mkdir(parents=True, exist_ok=True)
            subprocess.run(['bash', 'platform/build.sh', '-o', downloads.parent, 'fetch', *component['pins']], cwd=REPO,
                           check=True, stdout=subprocess.DEVNULL, env=os.environ | {'NK_LOCKS': env['NK_LOCKS']})
        external = [Path(os.path.realpath(env[variable])) for variable in
                    ('LLVM_ROOT', 'C906_ROOT', 'NK_DOWNLOADS', 'NK_GIT_DOWNLOADS', 'NANOKVM_PNPM_STORE')
                    if env.get(variable) and os.path.isdir(env[variable])]
        # The C906 compiler loads LLVM's libraries through a link next to its directory.
        external = [path.parent if str(path) == os.path.realpath(env.get('C906_ROOT', '')) else path for path in external]
        needs = [need for need in table.order if need in component.get('needs', []) and need not in table.external(name)]
        view = self.view(name, [*external, self.output])
        # The first layer is on top. Relative names: the kernel limits the length of the option.
        layers = ':'.join([*reversed(needs), 'skeleton'])
        inside = [directory for directory in [*external, self.output] if directory.is_relative_to(REPO)]
        script = ['set -e', f'cd "{self.parts}"',
                  f'mount -t overlay overlay -o "userxattr,lowerdir={layers},upperdir={upper.name},workdir={work.name}" "{merged}"']
        for directory in inside:
            source = merged if directory == self.output else directory
            script.append(f'mount --bind "{source}" "{view / directory.relative_to(REPO)}"')
        if self.output not in inside:
            script.append(f'mount --bind "{merged}" "{self.output}"')
        script += [f'mount --rbind "{view}" "{REPO}"', f'cd "{REPO}"',
                   # Back to the caller's own user: tar and configure treat root differently.
                   f'exec unshare --user --map-user={os.getuid()} --map-group={os.getgid()} "$@"']
        log = self.parts / f'{name}.build.log'
        start = time.monotonic()
        with log.open('wb') as stream:
            status = subprocess.run(
                ['unshare', '--user', '--map-root-user', '--mount', 'bash', '-c', '\n'.join(script), 'component', 'bash',
                 '-euo', 'pipefail', '-c', table.command(name, self.output / component.get('at', ''))],
                env=env, stdout=stream, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL).returncode
        if status:
            sys.stderr.write(''.join(log.read_text(errors='replace').splitlines(True)[-60:]))
            fail(f'{name} failed. Its files are in {upper}, the log in {log}. A file, function or command that '
                 'is missing although the repository has it is not declared in the component table')
        if table.step and 'steps' in component:
            subprocess.run([*table.step['check'].split(), upper, *component['steps']], cwd=REPO, check=True)
        results = upper / component.get('at', '')
        results.mkdir(parents=True, exist_ok=True)
        log.rename(results / log.name)
        if component.get('checked'):
            subprocess.run(['python3', WARNINGS, results, log.stem], cwd=REPO, check=True)
        if name not in self.whole:
            self.prune(name, upper)
        for directory in (work, merged, view):
            remove(directory)
        if self.cache and name not in self.whole:
            self.cache.mkdir(parents=True, exist_ok=True)
            archive = self.archive(name)
            partial = archive.with_suffix('.part')
            subprocess.run(['tar', '--sort=name', '--numeric-owner', '-I', 'zstd -T0 -6', '-cf', partial, '-C',
                            results, '.'], check=True)
            partial.rename(archive)
        upper.rename(self.parts / name)
        return time.monotonic() - start

    def prune(self, name, upper):
        """Keep the declared results. Refuse a step that removed something of another component."""
        component = self.table.components[name]
        keep, drop = component.get('keep'), component.get('drop', [])
        for directory, folders, files in os.walk(upper, topdown=False):
            for entry in [*files, *folders]:
                path = Path(directory) / entry
                relative = path.relative_to(upper / component.get('at', ''))
                if not path.is_symlink() and path.is_char_device():
                    fail(f'{name} deletes {relative}, which another component made')
                # A directory the step left empty is a result like a file: packages contain it.
                folder = path.is_dir() and not path.is_symlink()
                if folder and any(path.iterdir()):
                    continue
                logs = len(relative.parts) == 1 and path.suffix in ('.log', '.trace')
                if relative.parts[0] == 'tmp' or not logs and (
                        keep is not None and not matches(relative, keep) or
                        matches(relative, drop)):
                    path.rmdir() if folder else path.unlink()

    def lay_out(self, names):
        """OUTPUT with the results, as links: the parts are not needed afterwards."""
        for name in ['skeleton', *names]:
            subprocess.run(['cp', '-alf', f'{self.parts / name}/.', self.output], check=True)
        remove(self.parts)

    def run(self, use):
        if self.output.exists() and any(self.output.iterdir()):
            fail(f'{self.output} exists; use a new output directory')
        if re.search(r'[\s",:\\]', f'{self.output}{REPO}'):
            fail('the output directory and the checkout need paths without spaces, quotes, commas and colons')
        # A failed build left finished parts and logs; their inputs may have changed since.
        if self.parts.exists():
            remove(self.parts)
        self.prepare()
        self.output.mkdir(parents=True, exist_ok=True)
        plan = self.table.plan(use, self.available())
        print(f'From the cache: {" ".join(plan["restore"]) or "nothing"}\nTo build: {" ".join(plan["build"]) or "nothing"}', flush=True)
        failed = []
        for name in self.table.order:
            if name in plan['restore']:
                self.restore(name)
            elif name in plan['build']:
                if set(self.table.components[name].get('needs', [])) & set(failed):
                    failed.append(name)
                    continue
                try:
                    print(f'{name}: {self.build(name):.0f} s', flush=True)
                except (SystemExit, subprocess.CalledProcessError) as error:
                    # Build what does not need it: the next run finds that in the cache.
                    print(error, file=sys.stderr, flush=True)
                    failed.append(name)
        if failed:
            fail(f'not built: {" ".join(failed)}')
        self.lay_out([name for name in self.table.order if name in plan['restore'] + plan['build']])


def remove(directory):
    """rmtree for overlayfs work directories, which have no permissions."""
    for path, folders, _ in os.walk(directory):
        for folder in folders:
            if not os.path.islink(os.path.join(path, folder)):
                os.chmod(os.path.join(path, folder), 0o700)
    shutil.rmtree(directory)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('table', type=Path)
    commands = parser.add_subparsers(dest='command', required=True)
    keys = commands.add_parser('keys')
    keys.add_argument('--relative', action='store_true')
    keys.add_argument('names', nargs='*')
    plan = commands.add_parser('plan')
    plan.add_argument('--have', help='components in the cache (default: those in COMPONENT_CACHE)')
    build = commands.add_parser('build')
    for command in (plan, build):
        command.add_argument('--for', dest='use', default='all', help='only what this use needs (the table\'s "for")')
    build.add_argument('--whole', default='', help='components to build and keep with their sources and build trees')
    build.add_argument('output', type=Path, nargs='?')
    args = parser.parse_args()
    os.umask(0o022)
    table = Table(args.table)
    output = getattr(args, 'output', None) or os.environ.get('NK_OUT') or fail('set NK_OUT to the output directory')
    work = Build(table, Path(output).resolve())
    if args.command == 'build':
        work.whole = set(filter(None, args.whole.split(',')))
        if unknown := work.whole - table.components.keys():
            fail(f'unknown component: {" ".join(sorted(unknown))}')
        work.run(args.use)
        return
    if any('version' in table.components[name] for name in table.order):
        work.prepare()
    if args.command == 'keys':
        table.relative = args.relative
        for name in args.names or table.order:
            if args.names or not table.components[name].get('external'):
                print(name, table.key(name, work.output))
    else:
        have = work.available() if args.have is None else set(filter(None, args.have.split(',')))
        files = {name: work.file(name) for name in table.order if not table.components[name].get('external')}
        print(json.dumps(table.plan(args.use, have) | {'files': files}))


if __name__ == '__main__':
    main()
