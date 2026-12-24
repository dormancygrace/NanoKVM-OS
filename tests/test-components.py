#!/usr/bin/env python3
"""The component cache: what makes a key, and what a component may see (scripts/components.py)."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
TABLE = '''
[table]
locks = ["pins"]

[headers]
run = "mkdir -p $NK_OUT/include/empty; cp in/header $NK_OUT/include/; echo object > $NK_OUT/include/x.o"
files = ["in/header"]
drop = ["**/*.o"]

[server]
run = "source $NK_FUNCTIONS; (greet; cat $NK_OUT/include/header pins) > $NK_OUT/server"
needs = ["headers"]
files = ["in/server"]
locked = ["ssl"]
for = ["image"]

[web]
run = "cat in/web > $NK_OUT/web"
files = ["in/web"]
for = ["image"]
'''
FUNCTIONS = '''#!/bin/bash
who() { echo "$1"; }
greet() { who server; cat in/server; }
unused() { echo 1; }
declare -f
'''


class Components(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.repo = Path(temp.name) / 'repo'
        self.output = Path(temp.name) / 'out'
        self.env = os.environ | {'COMPONENT_CACHE': str(Path(temp.name) / 'cache'), 'NK_OUT': str(self.output)}
        for path, content in {'table.toml': TABLE, 'platform/build.sh': FUNCTIONS, 'pins': 'ssl 1\nzlib 1\n',
                              'in/header': 'h\n', 'in/server': 's\n', 'in/web': 'w\n'}.items():
            self.write(path, content)
        (self.repo / 'scripts').mkdir()
        shutil.copy(ROOT / 'scripts/components.py', self.repo / 'scripts')
        subprocess.run(['git', 'init', '-q'], cwd=self.repo, check=True)

    def write(self, path, content):
        file = self.repo / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text(content)

    def run_tool(self, *args, check=True):
        result = subprocess.run(['python3', 'scripts/components.py', 'table.toml', *args], cwd=self.repo, env=self.env,
                                capture_output=True, text=True)
        if check and result.returncode:
            self.fail(result.stdout + result.stderr)
        return result

    def build(self, use='image'):
        shutil.rmtree(self.output, ignore_errors=True)
        return self.run_tool('build', '--for', use).stdout.split('To build: ')[1].splitlines()[0].split()

    def replace(self, path, old, new):
        text = (self.repo / path).read_text()
        self.assertIn(old, text)
        self.write(path, text.replace(old, new))

    def test_only_the_changed_component_is_built(self):
        self.assertEqual(self.build(), ['headers', 'server', 'web'])
        self.assertEqual((self.output / 'server').read_text(), 'server\ns\nh\nssl 1\n')
        # A complete cache needs neither a build nor the parts the results were made from.
        self.assertEqual(self.build(), ['nothing'])
        self.assertFalse((self.output / 'include').exists())
        for path, old, new, rebuilt in (('in/web', 'w', 'W', ['web']), ('in/server', 's', 'S', ['server']),
                                        ('platform/build.sh', 'echo "$1"', 'echo "$1!"', ['server']),
                                        ('platform/build.sh', 'echo 1', 'echo 2', ['nothing']),
                                        ('pins', 'zlib 1', 'zlib 2', ['nothing']), ('pins', 'ssl 1', 'ssl 2', ['server']),
                                        ('in/header', 'h', 'H', ['headers', 'server'])):
            self.replace(path, old, new)
            self.assertEqual(self.build(), rebuilt, (path, new))
        self.assertEqual((self.output / 'server').read_text(), 'server!\nS\nH\nssl 2\n')
        self.build('all')
        self.assertTrue((self.output / 'include/header').exists())
        self.assertTrue((self.output / 'include/empty').is_dir())
        self.assertFalse((self.output / 'include/x.o').exists())
        shutil.rmtree(self.output)
        self.run_tool('build', '--for', 'all', '--whole', 'headers')
        self.assertTrue((self.output / 'include/x.o').exists())

    def test_undeclared_inputs_fail(self):
        for run in ('cat in/server', 'source $NK_FUNCTIONS; f=unused; $f', 'cat $NK_OUT/include/header'):
            self.write('table.toml', TABLE.replace('cat in/web', run))
            shutil.rmtree(self.output, ignore_errors=True)
            shutil.rmtree(self.output.with_name('out.parts'), ignore_errors=True)
            result = self.run_tool('build', check=False)
            self.assertIn('web failed', result.stderr)

    def test_a_failed_build_can_be_repeated(self):
        self.replace('table.toml', 'cat in/web', 'false; cat in/web')
        self.assertIn('web failed', self.run_tool('build', '--for', 'image', check=False).stderr)
        self.replace('table.toml', 'false; cat in/web', 'cat in/web')
        self.assertEqual(self.build(), ['web'])

    def test_a_changed_check_judges_again(self):
        self.replace('table.toml', 'cat in/web', 'echo warning: w; cat in/web')
        self.build()
        self.write('soc/sg2002/llvm/check-warnings.py', '')
        self.write('table.toml', (self.repo / 'table.toml').read_text() + 'checked = true\n')
        self.assertEqual(self.build(), ['web'])
        self.assertEqual(self.build(), ['nothing'])
        shutil.copy(ROOT / 'soc/sg2002/llvm/check-warnings.py', self.repo / 'soc/sg2002/llvm')
        shutil.rmtree(self.output)
        self.assertIn('not built: web', self.run_tool('build', check=False).stderr)

    def test_the_content_of_a_file_named_by_the_environment_counts(self):
        self.replace('table.toml', 'cat in/web', 'cat $PROFILE in/web')
        self.write('table.toml', (self.repo / 'table.toml').read_text() + 'env_files = ["PROFILE"]\n')
        for profile, name in ((self.repo.with_name('profile'), '../profile'), (self.repo / 'profile', 'profile')):
            self.env['PROFILE'] = name
            for content in ('1', '2'):
                profile.write_text(content)
                self.assertEqual(self.build()[-1], 'web')
                self.assertEqual((self.output / 'web').read_text(), content + 'w\n')
            self.assertEqual(self.build(), ['nothing'])
            profile.unlink()
            shutil.rmtree(self.output)
            self.assertIn('web failed', self.run_tool('build', '--for', 'image', check=False).stderr)

    def test_plan(self):
        plan = json.loads(self.run_tool('plan', '--for', 'image', '--have', 'headers,web').stdout)
        self.assertEqual(plan.pop('files').keys(), {'headers', 'server', 'web'})
        self.assertEqual(plan,
                         {'build': ['server'], 'restore': ['headers', 'web'], 'external': []})


if __name__ == '__main__':
    unittest.main()
