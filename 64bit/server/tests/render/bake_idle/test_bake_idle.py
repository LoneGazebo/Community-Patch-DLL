"""The idle bakes after a load (ticket 0749; server/src/render/srv_bake_idle.h): runs bake_idle_test.exe.

    C5_BAKE_IDLE_BUILD=DIR/bin PYTEST_DISABLE_PLUGIN_AUTOLOAD=1 python -I -m pytest -q -p no:cacheprovider server/tests/render/bake_idle

DIR from build_bake_idle_tests.py (DIR/bin-asan for the ASan build). Without C5_BAKE_IDLE_BUILD every test FAILS (a run with
skipped tests counts as failed, COMMON rule 9).
"""
import os
import subprocess
from pathlib import Path

import pytest

NOWIN = 0x08000000


def exe():
    d = os.environ.get('C5_BAKE_IDLE_BUILD')
    if not d:
        pytest.fail('C5_BAKE_IDLE_BUILD is not set (the folder holding bake_idle_test.exe)')
    p = Path(d) / 'bake_idle_test.exe'
    if not p.exists():
        pytest.fail(f'{p} missing')
    return p


def test_in_process_suite():
    cp = subprocess.run([str(exe())], capture_output=True, text=True, errors='replace', timeout=120, creationflags=NOWIN)
    print(cp.stdout[-4000:])
    print(cp.stderr[-4000:])
    assert cp.returncode == 0, cp.stdout[-2000:] + cp.stderr[-2000:]
    assert 'bake_idle_test: OK' in cp.stdout
    assert 'CHECK FAILED' not in cp.stderr
