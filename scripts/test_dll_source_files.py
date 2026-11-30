#!/usr/bin/env python3
"""
Tests of dll_source_files.py on a copy of this repository's build files (standard library only):

    python scripts/test_dll_source_files.py

Each test copies CvGameCoreDLL_Expansion2/ and the clang build scripts into a temporary folder (no git there, so
files move with os.replace) and checks that every build file comes back byte for byte.
"""

import hashlib
import io
import shutil
import sys
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parent
sys.path.insert(0, str(HERE))
import dll_source_files as dsf  # noqa: E402

PROJECT = REPO / dsf.PROJECT_DIR
BUILD_FILE_SUFFIXES = ('.vcxproj', '.vcxproj.filters')


def build_files(root: Path):
    out = sorted(p for p in (root / dsf.PROJECT_DIR).iterdir() if p.name.lower().endswith(BUILD_FILE_SUFFIXES))
    out += sorted(root.glob('build_vp_clang*.py'))
    baseline = root / dsf.BASELINE
    if baseline.is_file():
        out.append(baseline)
    return out


def digest(root: Path):
    return {p.relative_to(root).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in build_files(root)}


def run(root: Path, *args):
    out, err = io.StringIO(), io.StringIO()
    with redirect_stdout(out), redirect_stderr(err):
        rc = dsf.main(['--root', str(root)] + list(args))
    return rc, out.getvalue() + err.getvalue()


class CopyTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        shutil.copytree(PROJECT, self.root / dsf.PROJECT_DIR)
        for p in REPO.glob('build_vp_clang*.py'):
            shutil.copy2(p, self.root / p.name)
        # A narrowing baseline as the 64-bit build in 64bit/ keeps it: rename and move update its file column.
        b = self.root / dsf.BASELINE
        b.parent.mkdir(parents=True)
        b.write_bytes(b'# test baseline\nconfig\tcount\tfile\tcol\tmessage\tcode\tlines\n'
                      b'debug\t1\tCvGameCoreDLL_Expansion2/CvGlobals.cpp\t9\tm\tc\t1\n')
        self.start = digest(self.root)

    def tearDown(self):
        self.tmp.cleanup()

    def ok(self, *args):
        rc, text = run(self.root, *args)
        self.assertEqual(rc, 0, text)
        return text

    def listed_everywhere(self, kind, path):
        repo = dsf.Repo(self.root)
        places = repo.places() if kind == 'ClCompile' else repo.xml
        return all(dsf.key(path) in {dsf.key(n) for n in p.listed(kind)} for p in places)

    def listed_nowhere(self, kind, path):
        return not dsf.Repo(self.root).listed_anywhere(kind, path)

    def test_round_trip_add_rename_move_remove(self):
        proj = self.root / dsf.PROJECT_DIR
        self.ok('add', 'CvZzRoundTrip.cpp', '--create')
        self.assertTrue((proj / 'CvZzRoundTrip.cpp').is_file())
        self.assertTrue((proj / 'CvZzRoundTrip.h').is_file())
        self.assertTrue(self.listed_everywhere('ClCompile', 'CvZzRoundTrip.cpp'))
        self.assertTrue(self.listed_everywhere('ClInclude', 'CvZzRoundTrip.h'))
        self.assertNotEqual(digest(self.root), self.start)

        self.ok('rename', 'CvZzRoundTrip.cpp', 'CvZzRenamed.cpp')
        self.assertFalse((proj / 'CvZzRoundTrip.cpp').exists())
        self.assertTrue((proj / 'CvZzRenamed.cpp').is_file() and (proj / 'CvZzRenamed.h').is_file())
        self.assertTrue(self.listed_everywhere('ClCompile', 'CvZzRenamed.cpp'))
        self.assertTrue(self.listed_nowhere('ClCompile', 'CvZzRoundTrip.cpp'))

        self.ok('move', 'CvZzRenamed.cpp', 'Lua')
        self.assertTrue((proj / 'Lua' / 'CvZzRenamed.cpp').is_file())
        self.assertTrue(self.listed_everywhere('ClCompile', 'Lua\\CvZzRenamed.cpp'))
        self.assertTrue(self.listed_everywhere('ClInclude', 'Lua\\CvZzRenamed.h'))

        self.ok('move', 'Lua/CvZzRenamed.cpp', '.')
        self.ok('remove', 'CvZzRenamed.cpp', '--delete')
        self.assertFalse((proj / 'CvZzRenamed.cpp').exists() or (proj / 'CvZzRenamed.h').exists())
        self.assertEqual(digest(self.root), self.start)

    def test_round_trip_keeps_lf_files(self):
        # A checkout without CRLF conversion has the .py scripts with LF line ends: new lines must follow them.
        for p in self.root.glob('build_vp_clang*.py'):
            p.write_bytes(p.read_bytes().replace(b'\r\n', b'\n'))
        self.start = digest(self.root)
        self.ok('add', 'CvZzLf.cpp', '--create', '--no-header')
        data = (self.root / 'build_vp_clang.py').read_bytes()
        self.assertIn(b"CvZzLf.cpp',\n", data)
        self.assertNotIn(b'\r\n', data)
        self.ok('remove', 'CvZzLf.cpp', '--delete')
        self.assertEqual(digest(self.root), self.start)

    def test_unlisted_header_moves_with_its_cpp(self):
        proj = self.root / dsf.PROJECT_DIR
        self.ok('add', 'CvZzU.cpp', '--create', '--no-header')
        (proj / 'CvZzU.h').write_bytes(b'#pragma once\r\n')
        text = self.ok('rename', 'CvZzU.cpp', 'CvZzV.cpp')
        self.assertIn('(listed nowhere)', text)
        self.assertTrue((proj / 'CvZzV.cpp').is_file() and (proj / 'CvZzV.h').is_file())
        self.ok('remove', 'CvZzV.cpp', '--delete')
        self.assertFalse((proj / 'CvZzV.cpp').exists() or (proj / 'CvZzV.h').exists())
        self.assertEqual(digest(self.root), self.start)

    def test_add_fills_only_the_places_that_lack_a_file(self):
        p = self.root / 'build_vp_clang_sdk.py'
        data = p.read_bytes()
        p.write_bytes(b''.join(l for l in data.splitlines(keepends=True) if b'\\\\CvGlobals.cpp' not in l))
        self.assertNotEqual(digest(self.root), self.start)
        text = self.ok('add', 'CvGlobals.cpp')
        self.assertIn('already listed', text)
        self.assertEqual(digest(self.root), self.start)

    def test_rename_updates_baseline_and_back(self):
        self.ok('rename', 'CvGlobals.cpp', 'CvGlobalsZz.cpp')
        text = (self.root / dsf.BASELINE).read_text()
        self.assertIn('CvGameCoreDLL_Expansion2/CvGlobalsZz.cpp', text)
        self.assertTrue(self.listed_everywhere('ClCompile', 'CvGlobalsZz.cpp'))
        self.ok('rename', 'CvGlobalsZz.cpp', 'CvGlobals.cpp')
        self.assertEqual(digest(self.root), self.start)

    def test_existing_header_readded_like_by_hand(self):
        # Lua\CvLuaMajorCivIndex.h was added by hand to the default and VoxPopuli projects: taking it out of
        # every file and adding it back must give those files their exact bytes again.
        repo = dsf.Repo(self.root)
        had = [p.file.path for p in repo.xml if dsf.key('Lua\\CvLuaMajorCivIndex.h')
               in {dsf.key(n) for n in p.listed('ClInclude')}]
        if not had:
            self.skipTest('this tree has no Lua\\CvLuaMajorCivIndex.h')
        before = {p: p.read_bytes() for p in had}
        self.ok('remove', 'Lua/CvLuaMajorCivIndex.h')
        self.ok('add', 'Lua/CvLuaMajorCivIndex.h')
        for p in had:
            self.assertEqual(p.read_bytes(), before[p], p.name)

    def test_dry_run_writes_nothing(self):
        (self.root / dsf.PROJECT_DIR / 'CvZzDry.cpp').write_bytes(b'#include "CvGameCoreDLLPCH.h"\r\n')
        text = self.ok('add', 'CvZzDry.cpp', '--dry-run')
        self.assertIn('+    <ClCompile Include="CvZzDry.cpp" />', text)
        self.assertEqual(digest(self.root), self.start)
        self.ok('rename', 'CvGlobals.cpp', 'CvGlobalsZz.cpp', '--dry-run')
        self.assertTrue((self.root / dsf.PROJECT_DIR / 'CvGlobals.cpp').is_file())
        self.assertEqual(digest(self.root), self.start)

    def test_check_sees_a_file_missing_from_one_place(self):
        (self.root / dsf.PROJECT_DIR / 'CvZzCheck.cpp').write_bytes(b'#include "CvGameCoreDLLPCH.h"\r\n')
        self.ok('add', 'CvZzCheck.cpp')
        rc, text = run(self.root, 'check', '--place', 'VoxPopuli', '--place', 'build_vp')
        before_problems = text
        # Take it out of one clang script by hand: check must name that script and the file.
        p = self.root / 'build_vp_clang_sdk.py'
        data = p.read_bytes()
        p.write_bytes(b''.join(l for l in data.splitlines(keepends=True) if b'CvZzCheck.cpp' not in l))
        rc, text = run(self.root, 'check', '--place', 'VoxPopuli', '--place', 'build_vp')
        self.assertEqual(rc, 1)
        self.assertIn('build_vp_clang_sdk.py lacks 1: CvZzCheck.cpp', text)
        self.assertNotIn('CvZzCheck.cpp', before_problems)

    def test_refusals(self):
        rc, text = run(self.root, 'add', 'CvZzMissing.cpp')
        self.assertEqual(rc, 2)
        self.assertIn('not on disk', text)
        rc, text = run(self.root, 'rename', '_precompile.cpp', 'x.cpp')
        self.assertEqual(rc, 2)
        rc, text = run(self.root, 'remove', '../outside.cpp')
        self.assertEqual(rc, 2)
        rc, text = run(self.root, 'rename', 'CvGlobals.cpp', 'CvUnit.cpp')
        self.assertEqual(rc, 2)
        self.assertIn('already listed', text)
        self.assertEqual(digest(self.root), self.start)


if __name__ == '__main__':
    unittest.main(verbosity=2)
