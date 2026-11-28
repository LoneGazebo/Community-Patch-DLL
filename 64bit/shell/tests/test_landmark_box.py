"""Ticket 0792 (D269 step F): the EXE's landmark cull box under the patch, shell/composite/landmark_box.cpp.

- landmark_box_test.exe (shell/tests/landmark_box_test.cpp, built by shell\\build.cmd): the 10 byte patterns on fake images
  of both known builds (each one broken alone is refused, a symbol not carried is refused, the walk's literal is read from
  the image and 0 is refused); the widening rules: the motion margin (motion x gain + lead, the cap, a jump, a box not
  finite), the sweep strip on one view, two wrap views on 400 random boxes x 8 strips (their test regions never overlap,
  no box shrinks, a sweep covers every sampled point of the world), boxes that already meet left alone, the inner integer
  box and its clamping; the pass-through on a fake A manager's type-34 list (the key off: nothing written, the box still
  read; on: only the vis object's node swapped, under the lock; not owned: the snapshot as it is; owned: the box grown on
  the side of the motion, the rest of the snapshot and the other listener unchanged; the tap's box words; a load's sweep
  after the settle Presents, one strip per snapshot; a new registration: the old node retired; a held lock; off: the
  listener's word back; two views; an unreadable vis object).
- the patterns against the builds' EXEs themselves: test_exe_tables_shell_b.py (the local tables, gen_table.py).
- the wiring: the composite calls it before the model filter, reads and logs its five keys, the shipped ini carries them,
  the model filter writes the box into the tap's header and tells it the latch.
Skipped counts as failed (conftest.py).
"""
import re
import subprocess

import pytest

import shellrun

MIN_UNIT_CHECKS = 100   # 2026-11-27: section 1 runs once per known build (a lower bound)


def run_unit(built):
    exe = built / "landmark_box_test.exe"
    if not exe.exists():
        pytest.fail("landmark_box_test.exe missing in %s: rebuild with shell\\build.cmd" % built)
    return subprocess.run([str(exe)], capture_output=True, text=True, timeout=120, creationflags=subprocess.CREATE_NO_WINDOW)


def test_landmark_box_unit(built):
    p = run_unit(built)
    assert p.returncode == 0, p.stdout + p.stderr
    m = re.search(r"landmark_box_test: OK (\d+) checks", p.stdout)
    assert m and int(m.group(1)) >= MIN_UNIT_CHECKS, p.stdout
    for part in ("patterns", "widening", "pass-through"):
        assert "landmark_box_test: %s: done" % part in p.stdout, p.stdout


def test_landmark_box_unit_runs_both_builds(built):
    p = run_unit(built)
    assert p.returncode == 0, p.stdout + p.stderr
    for sb in ("4390913", "26577625"):
        assert re.search(r"landmark_box_test: patterns on .*%s.*: done" % sb, p.stdout), p.stdout


def test_composite_wires_the_landmark_box():
    src = (shellrun.SHELL / "composite" / "shell_composite.cpp").read_text(encoding="utf-8")
    assert '#include "landmark_box.h"' in src
    i_box, i_uf = src.find("LandmarkBox_OnPresent(lbe);"), src.find("UnitFilter_OnPresent(ue);")
    assert 0 < i_box < i_uf   # before the model filter: its box goes into this Present's tap
    for key in ("landmark_box", "landmark_box_sweep", "landmark_box_lead", "landmark_box_gain", "landmark_box_cap"):
        assert 'get(L"%s", v, MAX_PATH)' % key in src and 'add("%s", "%%d", ' % key in src, key
    ini = (shellrun.SHELL / "composite" / "shell_composite.ini").read_text(encoding="utf-8")
    for line in ("landmark_box=1", "landmark_box_sweep=16", "landmark_box_lead=64", "landmark_box_gain=150", "landmark_box_cap=2048"):
        assert re.search(r"^%s$" % line, ini, re.M), line
    uf = (shellrun.SHELL / "composite" / "unit_filter.cpp").read_text(encoding="utf-8")
    assert "LandmarkBox_TapBox(&bf, bx, &bc);" in uf and "h->boxFlags = bf;" in uf
    assert "LandmarkBox_SetOwned(" in uf
    build = (shellrun.SHELL / "build.cmd").read_text(encoding="utf-8")
    assert '"%ROOT%composite\\landmark_box.cpp"' in build and "landmark_box_test.exe" in build
    pats = (shellrun.SHELL.parent / "exebuild" / "patterns.txt").read_text(encoding="utf-8")
    assert re.search(r"^shell/composite/landmark_box\.cpp$", pats, re.M)


X_RE = re.compile(r'X\(\s*([A-Za-z0-9_]+)\s*,\s*"((?:[^"\\]|\\.)*)"\s*,\s*"([^"]*)"\s*\)')


@pytest.mark.parametrize("rel", ["shell/composite/landmark_box.cpp", "shell/composite/landmark_box.h"])
def test_no_va_literal_and_rows_name_symbols(rel):
    """As test_exe_tables_shell_b.py for the other taps: no hex literal in the EXE's address range outside the pattern rows
    (D202: the addresses are the build table's), and every row names catalogue symbols."""
    import sys
    sys.path.insert(0, str(shellrun.REPO))
    from tools.exebuild import table
    text = (shellrun.REPO / rel).read_text(encoding="utf-8")
    src = X_RE.sub("", text)
    bad = [m.group(0) for m in re.finditer(r"0x([0-9A-Fa-f]{6,8})\b", src) if 0x400000 <= int(m.group(1), 16) < 0x6900000]
    assert not bad, (rel, bad)
    names = table.by_name()
    rows = X_RE.findall(text)
    assert len(rows) == (10 if rel.endswith(".cpp") else 0), (rel, len(rows))
    for at, name, tmpl in rows:
        assert at.startswith("VPX_") and at[4:] in names, (rel, name, at)
        for op in re.findall(r"[RC]\(([^)]*)\)", tmpl):
            assert op.replace("VPX_", "") in names, (rel, name, op)


def test_every_row_matches_both_golden_exes():
    """Every row against the golden EXE of both known builds, with this catalogue's local tables (gen_table's rules, and a
    pattern of 16 bytes or more exactly once in the image). Missing tables or golden copies fail naming them."""
    import exe_golden
    from tools.exebuild import gen_table, pe32, table
    rel = "shell/composite/landmark_box.cpp"
    syms = table.symbols()
    names = {s.name for s in syms}
    by_anchor = {s.anchor: s.name for s in syms if s.anchor is not None}
    rows = exe_golden.rows(rel)
    assert len(rows) == 10
    for build in exe_golden.BUILDS:
        pe = pe32.PE(str(exe_golden.golden(build)))
        vals = exe_golden.values(build)
        bad = [(name, at, reason) for _f, name, at, res, reason in gen_table.check_patterns(rows, pe, vals, by_anchor, names)
               if res != "OK"]
        assert not bad, (build, [(n, a) for n, a, _r in bad])
        # each row once in the image (masked bytes free; C() tokens from the row's own address)
        image = b"".join(pe.read_rva(s["rva"], max(s["vsize"], s["raw_size"])) or b"" for s in pe.sections)
        for _f, name, at, tmpl in rows:
            resolve = lambda o: vals.get(gen_table.operand_symbol(o, by_anchor, names))   # noqa: E731
            at_va = vals.get(gen_table.operand_symbol(at, by_anchor, names))
            exp = gen_table.expected_bytes(gen_table.parse_template(tmpl), resolve, at_va)
            rx = b"".join(b"." if v is None else re.escape(bytes([v])) for v in exp)
            assert len(re.findall(rx, image, re.S)) == 1, (build, name)
