#!/usr/bin/env python3
"""The versions the Release workflow selects on each branch."""
import importlib.util
from pathlib import Path
import sys
import unittest

SCRIPTS = Path(__file__).resolve().parents[1] / 'scripts'
sys.path.insert(0, str(SCRIPTS))
import release_assets

spec = importlib.util.spec_from_file_location('next_release', SCRIPTS / 'next-release.py')
selector = importlib.util.module_from_spec(spec)
spec.loader.exec_module(selector)


def releases(*tags, drafts=()):
    return [{'tag_name': t, 'draft': t in drafts, 'prerelease': '-beta' in t} for t in (*tags, *drafts)]


class NextReleaseTests(unittest.TestCase):
    def select(self, published, kind, ref='main', **options):
        result = selector.next_release(published, kind, ref, **options)
        return result['version'], result['previous']

    def refused(self, message, published, kind, ref='main', **options):
        with self.assertRaisesRegex(ValueError, message):
            selector.next_release(published, kind, ref, **options)

    def test_main_follows_the_newest_major(self):
        history = releases('v4.6.0', 'v5.4.0')
        self.assertEqual(self.select(history, 'patch'), ('v5.4.1', 'v5.4.0'))
        self.assertEqual(self.select(history, 'minor'), ('v5.5.0', 'v5.4.0'))
        self.assertEqual(self.select(history, 'major'), ('v6.0.0', 'v5.4.0'))
        history += releases('v6.0.0')
        self.assertEqual(self.select(history, 'patch'), ('v6.0.1', 'v6.0.0'))
        history += releases('v29.1.3')
        self.assertEqual(self.select(history, 'minor'), ('v29.2.0', 'v29.1.3'))
        self.assertEqual(self.select(history, 'major'), ('v30.0.0', 'v29.1.3'))

    def test_drafts_reserve_a_major(self):
        self.assertEqual(self.select(releases('v5.4.0', drafts=('v6.0.0',)), 'major'), ('v7.0.0', 'v5.4.0'))

    def test_v4_stays_on_4(self):
        history = releases('v4.6.0', 'v5.4.0', 'v6.0.0')
        self.assertEqual(self.select(history, 'minor', 'v4'), ('v4.7.0', 'v4.6.0'))
        self.refused('v4 stays on 4.x', history, 'major', 'v4')

    def test_first_release_of_a_line_uses_its_baseline(self):
        history = releases('v4.6.0')
        for baseline, version in (('v5.0.0', 'v5.0.0'), ('v6.2.0', 'v6.2.0'), ('v4.6.0', 'v5.0.0'), ('', 'v5.0.0')):
            self.assertEqual(self.select(history, 'patch', baseline=baseline)[0], version)
        self.assertEqual(self.select(releases('v5.4.0'), 'patch', 'v4', baseline='v5.4.0')[0], 'v4.0.0')

    def test_release_branch_ends_with_the_next_major(self):
        history = releases('v4.5.0', 'v5.4.0')
        self.assertEqual(self.select(history, 'patch', 'release/5.4'), ('v5.4.1', 'v5.4.0'))
        self.assertEqual(self.select(history, 'patch', 'release/4.5'), ('v4.5.1', 'v4.5.0'))
        self.refused('patch releases only', history, 'major', 'release/5.4')
        self.refused('v6.0.0 is released already', history + releases('v6.0.0'), 'patch', 'release/5.4')

    def test_beta_of_a_major(self):
        history = releases('v5.4.0')
        self.assertEqual(self.select(history, 'major', channel='beta'), ('v6.0.0-beta', 'v5.4.0'))
        history += releases('v6.0.0-beta')
        self.assertEqual(self.select(history, 'major', channel='beta'), ('v6.0.0-beta.1', 'v6.0.0-beta'))
        self.assertEqual(self.select(history, 'patch'), ('v5.4.1', 'v5.4.0'))
        self.refused('newer beta target', history, 'patch', channel='beta')


class ReleaseAssetTests(unittest.TestCase):
    def test_pro_is_released_with_every_major_after_4(self):
        for tag, name in (('v5.4.0', '5.4.0-pro-beta.tar'), ('v6.0.0', '6.0.0-pro-beta.tar'),
                          ('v29.1.3-beta.2', '29.1.3-pro-beta.2.tar')):
            self.assertEqual(release_assets.pro_installer_name(tag), name)
        for tag in ('v4.6.0', 'v3.9.0', 'v6.0', '6.0.0'):
            self.assertFalse(release_assets.is_current(tag))
            with self.assertRaises(ValueError):
                release_assets.pro_installer_name(tag)


if __name__ == '__main__':
    unittest.main()
