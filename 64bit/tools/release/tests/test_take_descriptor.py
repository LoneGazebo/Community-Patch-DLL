"""Ticket 0837: a release take refuses a descriptor that is not the shipped product's (shell_config "i3" and a
non-empty option set) unless the take says --test-only; --test-only never goes with --for-owner; the repository
descriptors carry the shipped set. Beta 5's first take started from a descriptor without either field, built no
compositor and both product HI journeys passed on it.

    python -I -X utf8 -m pytest -q -p no:cacheprovider tools/release/tests/test_take_descriptor.py

Hermetic: fake stages and a fake quietlock.py (test_take_release.py's fixture); no gate, lock, build or game.
"""
import importlib.util
import json
import subprocess
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
sys.path.insert(0, str(HERE))
import take_release as tr  # noqa: E402
import descriptor  # noqa: E402
import export_fixture as xf  # noqa: E402  (ticket 0857: the example descriptor in an export)
import test_take_release as T  # noqa: E402  (its Fixture and write_desc only; its test classes are not imported)

# The set beta 4 (cand6) and beta 5's re-take (0759) shipped; release-builds.md section 9 lists each key's decision.
SHIPPED = {
    'Renderer': {'ServerUnits': 1, 'ServerCombat': 1, 'ServerCities': 1, 'ServerLandmarks': 1, 'ServerFarmFields': 1,
                 'ServerArc': 0, 'ServerPath': 0},
    'Performance': {'AiUpdateTickMs': 0, 'AiSkipVisualDrain': 1, 'AiDrainUnordered': 1, 'HiddenEmbarks': 1,
                    'GameEventsOneCrossing': 0},
}


def thin(path, **over):
    """A Release-9.9.9 descriptor from Release-5.4.8.json without shell_config and options (beta 5's first take)."""
    return T.write_desc(path, shell_config=None, options=None, **over)


class RepositoryDescriptors(unittest.TestCase):
    def setUp(self):
        xf.skip_without_releases()   # ticket 0857: these read the committed descriptors themselves

    def test_release_descriptors_carry_the_shipped_set(self):
        for tag in ('Release-5.5', 'Release-5.4.8'):
            with self.subTest(tag=tag):
                d = descriptor.load(tag)
                self.assertEqual(d.shell_config, 'i3')
                self.assertEqual(d.options, SHIPPED)
                self.assertEqual(tr.player_descriptor_missing(d), [])

    def test_current_release_is_one_of_them(self):
        self.assertIn(descriptor.current_tag(), ('Release-5.5', 'Release-5.4.8'))


class Missing(unittest.TestCase):
    def parse(self, **over):
        raw = xf.descriptor_raw('Release-5.5')
        for k, v in over.items():
            if v is None:
                raw.pop(k, None)
            else:
                raw[k] = v
        return descriptor.parse(raw, 'test.json', expect_tag='Release-5.5')

    def fields(self, d):
        return [m.split(':')[0] for m in tr.player_descriptor_missing(d)]

    def test_absent_both(self):
        self.assertEqual(self.fields(self.parse(shell_config=None, options=None)), ['shell_config', 'options'])

    def test_thin_and_i2(self):
        self.assertEqual(self.fields(self.parse(shell_config='thin', options=None)), ['shell_config', 'options'])
        self.assertEqual(self.fields(self.parse(shell_config='i2', options=None)), ['shell_config', 'options'])

    def test_i3_without_or_with_an_empty_set(self):
        self.assertEqual(self.fields(self.parse(options=None)), ['options'])
        self.assertEqual(self.fields(self.parse(options={})), ['options'])

    def test_the_words_name_absent_and_thin(self):
        m = tr.player_descriptor_missing(self.parse(shell_config=None, options=None))
        self.assertIn('absent', m[0])
        self.assertIn('no compositor', m[0])


class TakeRefusal(T.Fixture):
    """take_release.main: exit 2 naming the field, nothing written (no state.json, no driver.pid)."""

    def setUp(self):
        super().setUp()
        self.fork = self.tmp / 'fork'
        self.fork.mkdir()
        subprocess.run(['git', 'init', '-q', str(self.fork)], check=True)
        self.desc = self.tmp / 'desc.json'
        self.tj = self.tmp / 'tools.json'
        self.tj.write_text(json.dumps({'quietlock': self.tools['quietlock']}))

    def main(self, *extra):
        argv = ['Release-9.9.9', '--work', str(self.work), '--stages-dir', str(self.sd), '--tools', str(self.tj),
                '--fork', str(self.fork), '--descriptor', str(self.desc)]
        self.lines = []
        return tr.main(argv + list(extra), out=self.lines.append)

    def text(self):
        return '\n'.join(self.lines)

    def assertPassed(self, rc):
        """Past the descriptor check: the real candidate plan then stops at its first stage, which the fake stage
        folder does not have (exit 10, `survey ... missing`), with the state written."""
        self.assertEqual(rc, tr.EXIT_STOP, self.lines)
        self.assertIn('STOP survey', self.text())
        self.assertTrue((self.work / 'state.json').exists())

    def assertRefused(self, rc, *words):
        self.assertEqual(rc, tr.EXIT_ARGS, self.lines)
        for w in words:
            self.assertIn(w, self.text())
        self.assertFalse((self.work / 'state.json').exists())
        self.assertFalse((self.work / 'driver.pid').exists())
        self.assertEqual(self.count('a'), 0)

    def test_for_owner_thin_refused_naming_both_fields(self):
        thin(self.desc)
        self.assertRefused(self.main('--tier', 'validated', '--for-owner'), 'a take for the owner (--for-owner)',
                           'shell_config: absent', 'options: absent', 'ticket 0837')

    def test_for_owner_i3_without_options_refused_naming_options(self):
        T.write_desc(self.desc, shell_config='i3', options=None)
        self.assertRefused(self.main('--tier', 'validated', '--for-owner'), 'options: absent')
        self.assertNotIn('shell_config:', self.text())

    def test_a_take_without_test_only_is_refused_too(self):
        thin(self.desc)
        self.assertRefused(self.main(), 'a take not marked --test-only', 'shell_config: absent')

    def test_test_only_thin_take_runs_and_is_recorded(self):
        thin(self.desc)
        self.assertPassed(self.main('--test-only'))
        self.assertIs(self.state()['config']['test_only'], True)
        # recorded: the next run without the flag keeps it; --not-test-only takes it back and is refused
        self.assertPassed(self.main())
        self.assertRefused_after_state(self.main('--not-test-only'), 'a take not marked --test-only')

    def assertRefused_after_state(self, rc, words):
        self.assertEqual(rc, tr.EXIT_ARGS, self.lines)
        self.assertIn(words, self.text())
        self.assertFalse((self.work / 'driver.pid').exists())

    def test_test_only_with_for_owner_refused(self):
        T.write_desc(self.desc)
        self.assertRefused(self.main('--tier', 'validated', '--for-owner', '--test-only'),
                           '--for-owner and --test-only')

    def test_shipped_descriptor_runs_without_a_flag(self):
        T.write_desc(self.desc)   # Release-5.4.8.json's fields: shell_config i3 and the shipped set since 0837
        self.assertPassed(self.main())
        self.assertIs(self.state()['config']['test_only'], False)


class OwnerCheck(T.Fixture):
    def test_a_test_only_take_is_never_for_the_owner(self):
        """--owner-check: a state recorded --test-only answers NO (exit 10) whatever the journeys say."""
        self.work.mkdir(parents=True)
        st = {'format': tr.FORMAT, 'tag': 'Release-9.9.9', 'config': {'tier': 'validated', 'test_only': True},
              'runs': [], 'stages': [{'name': 'hi_journey', 'status': 'ok', 'outputs': {'verdict': 'passed'}}]}
        (self.work / 'state.json').write_text(json.dumps(st))
        lines = []
        rc = tr.owner_check_main('Release-9.9.9', self.work, None, lines.append)
        self.assertEqual(rc, tr.EXIT_STOP, lines)
        self.assertIn('marked --test-only', '\n'.join(lines))


def _load(name, path):
    if name not in sys.modules:
        spec = importlib.util.spec_from_file_location(name, str(path))
        mod = importlib.util.module_from_spec(spec)
        sys.modules[name] = mod
        spec.loader.exec_module(mod)
    return sys.modules[name]


class TierTakes(T.Fixture):
    """take_tier.py's drivers (serial and with places) start through Driver._take_driver_lock: the same refusal."""

    def setUp(self):
        xf.skip_without(tr.HERE / 'tiers', 'the release tiers')   # ticket 0857
        super().setUp()
        self.tt = _load('take_tier_0837', tr.HERE / 'tiers' / 'take_tier.py')
        p = self.tmp / 'thin.json'
        thin(p)
        self.thin = descriptor.load_file(p, expect_tag='Release-9.9.9')

    def cfg(self, **kw):
        return {'tmp': str(self.tmp), 'tier': 'hotfix', 'who': 'test0837', 'gate_wait': 0, 'for_owner': True, **kw}

    def test_serial_tier_driver_refuses(self):
        d = self.tt.TierDriver('Release-9.9.9', self.work, self.thin, self.cfg(), T.STAGES[:3], tools=self.tools,
                               stages_dir=self.sd, out=self.lines.append)
        with self.assertRaises(tr.ArgError) as e:
            d.run()
        self.assertIn('shell_config: absent', str(e.exception))
        self.assertFalse((self.work / 'state.json').exists())
        self.assertFalse((self.work / 'driver.pid').exists())

    def test_parallel_tier_driver_refuses(self):
        d = self.tt.ParallelTierDriver('Release-9.9.9', self.work, self.thin,
                                       self.cfg(places={'headless': 1, 'game': 1, 'gpu': 1, 'cpu_build': 1}),
                                       T.STAGES[:3], tools=self.tools, stages_dir=self.sd, out=self.lines.append)
        d.holds, d.after = {}, {}
        with self.assertRaises(tr.ArgError) as e:
            d.run()
        self.assertIn('options: absent', str(e.exception))
        self.assertFalse((self.work / 'driver.pid').exists())

    def test_test_only_tier_driver_runs(self):
        d = self.tt.TierDriver('Release-9.9.9', self.work, self.thin, self.cfg(for_owner=False, test_only=True),
                               T.STAGES[:3], tools=self.tools, stages_dir=self.sd, out=self.lines.append)
        self.assertEqual(d.run(), 0, self.lines)


if __name__ == '__main__':
    unittest.main()
