"""One-off 9087 (D286): the build setting C5_VP_RELEASE (tools/x64-dll/vp_release.py) and the readers that follow it.

Unset, empty or 5.5: main's pins, exactly the paths of before 9087 (deps/dll.lock, deps/i0.lock, proxy/model). 5.4.8:
deps/vp-5.4.8/ and proxy/model-vp-5.4.8/. Anything else refused. Each reader is loaded in a fresh subprocess so the
module-level paths are read with the environment of that case. Standard library and pytest only; no build is run.

    PYTEST_DISABLE_PLUGIN_AUTOLOAD=1 python -I -m pytest -q -p no:cacheprovider tools/x64-dll/tests/test_vp_release.py
"""
import importlib.util
import json
import os
import subprocess
import sys
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[3]
VP = REPO / 'tools' / 'x64-dll' / 'vp_release.py'
# Ticket 0857: the exported 64bit/ folder (no tracker/) carries main's pins only, not the 5.4.8 ones (deps/vp-5.4.8/,
# proxy/model-vp-5.4.8/: this repository's beta builds); there the 5.4.8 cases that read them skip, naming them.
needs_548 = pytest.mark.skipif(not (REPO / 'tracker').is_dir() and not (REPO / 'deps' / 'vp-5.4.8').is_dir(),
                               reason='an export: the 5.4.8 pins (deps/vp-5.4.8/, proxy/model-vp-5.4.8/) are not '
                                      'exported')


def _load():
    spec = importlib.util.spec_from_file_location('vp_release_t', VP)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


vp = _load()

# Each reader of a lock or of the model folder, as a short program printing the paths it took (JSON).
PROBE = r'''
import importlib.util, json, os, sys
from pathlib import Path
REPO = Path(sys.argv[1])
def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m); return m
out = {}
xb = load('xb', REPO / 'tools/x64-dll/build.py')
out['build.DLL_LOCK'] = str(xb.DLL_LOCK)
sys.path.insert(0, str(REPO / 'proxy/gen'))
import toolchain as tc
out['tc.DLL_LOCK'] = tc.DLL_LOCK
out['tc.MODEL_DIR'] = tc.MODEL_DIR
out['tc.SHARED_MODEL_DIR'] = tc.SHARED_MODEL_DIR
import build_info
out['build_info.lock'] = str(build_info._default_lock())
dp = load('dp', REPO / 'proxy/tools/derive_purity.py')
out['derive_purity.MODEL'] = dp.MODEL
sys.path.insert(0, str(REPO / 'tools/release'))
from stages import _common
out['release.deps_dir'] = str(_common.deps_dir())
out['release.model_dir'] = str(_common.model_dir())
print(json.dumps(out))
'''


def probe(value):
    env = {k: v for k, v in os.environ.items() if k != vp.ENV}
    if value is not None:
        env[vp.ENV] = value
    cp = subprocess.run([sys.executable, '-I', '-c', PROBE, str(REPO)], capture_output=True, text=True, env=env,
                        cwd=str(REPO), timeout=120)
    return cp


def norm(p):
    return os.path.normcase(os.path.normpath(str(p)))


@pytest.mark.parametrize('value', [None, '', '5.5', ' 5.5 '])
def test_default_is_main_pins(value):
    env = {} if value is None else {vp.ENV: value}
    assert vp.release(env) == '5.5'
    assert vp.dll_lock(env) == REPO / 'deps' / 'dll.lock'
    assert vp.i0_lock(env) == REPO / 'deps' / 'i0.lock'
    assert vp.model_dir(env) == REPO / 'proxy' / 'model'


@needs_548
def test_548_paths():
    env = {vp.ENV: '5.4.8'}
    assert vp.dll_lock(env) == REPO / 'deps' / 'vp-5.4.8' / 'dll.lock'
    assert vp.i0_lock(env) == REPO / 'deps' / 'vp-5.4.8' / 'i0.lock'
    assert vp.model_dir(env) == REPO / 'proxy' / 'model-vp-5.4.8'
    for p in (vp.dll_lock(env), vp.i0_lock(env), vp.model_dir(env)):
        assert p.exists(), p


@pytest.mark.parametrize('bad', ['5.4', '548', '5.5.0', 'vp55', 'latest'])
def test_unknown_value_refused(bad):
    with pytest.raises(vp.VpReleaseError) as e:
        vp.release({vp.ENV: bad})
    assert vp.ENV in str(e.value) and '5.4.8' in str(e.value)


def test_cli_refuses_unknown_value():
    env = dict(os.environ, **{vp.ENV: '5.4'})
    cp = subprocess.run([sys.executable, '-I', str(VP)], capture_output=True, text=True, env=env, timeout=60)
    assert cp.returncode == 2 and 'not a known Vox Populi release' in cp.stderr
    assert cp.stdout == ''


def test_build_py_stops_on_unknown_value():
    """A builder that loads build.py stops before anything is built (exit message names the setting)."""
    cp = probe('5.4')
    assert cp.returncode != 0
    assert 'C5_VP_RELEASE' in cp.stderr and 'not a known Vox Populi release' in cp.stderr


@pytest.mark.parametrize('value', [None, '5.5'])
def test_readers_default(value):
    cp = probe(value)
    assert cp.returncode == 0, cp.stderr[-2000:]
    got = json.loads(cp.stdout)
    lock, model = REPO / 'deps' / 'dll.lock', REPO / 'proxy' / 'model'
    for k in ('build.DLL_LOCK', 'tc.DLL_LOCK', 'build_info.lock'):
        assert norm(got[k]) == norm(lock), k
    for k in ('tc.MODEL_DIR', 'tc.SHARED_MODEL_DIR', 'derive_purity.MODEL', 'release.model_dir'):
        assert norm(got[k]) == norm(model), k
    assert norm(got['release.deps_dir']) == norm(REPO / 'deps')


def test_readers_548():
    cp = probe('5.4.8')
    assert cp.returncode == 0, cp.stderr[-2000:]
    got = json.loads(cp.stdout)
    lock, model = REPO / 'deps' / 'vp-5.4.8' / 'dll.lock', REPO / 'proxy' / 'model-vp-5.4.8'
    for k in ('build.DLL_LOCK', 'tc.DLL_LOCK', 'build_info.lock'):
        assert norm(got[k]) == norm(lock), k
    for k in ('tc.MODEL_DIR', 'derive_purity.MODEL', 'release.model_dir'):
        assert norm(got[k]) == norm(model), k
    # the shared, hand-written part stays in proxy/model for every release
    assert norm(got['tc.SHARED_MODEL_DIR']) == norm(REPO / 'proxy' / 'model')
    assert norm(got['release.deps_dir']) == norm(REPO / 'deps' / 'vp-5.4.8')


@needs_548
def test_548_locks_are_548():
    """The 5.4.8 locks name a Release-5.4.8 base and carry no user folder (deps/ is read by the export check too)."""
    for p in (vp.dll_lock({vp.ENV: '5.4.8'}), vp.i0_lock({vp.ENV: '5.4.8'})):
        t = p.read_text(encoding='utf-8')
        assert 'base' in t and 'Release-5.4.8 (7307aefdf)' in t, p
        assert 'Users/' not in t.replace('\\', '/'), p


@needs_548
def test_548_model_has_every_release_file():
    d = vp.model_dir({vp.ENV: '5.4.8'})
    for f in ('interfaces.json', 'slot-proof.json', 'lua.json', 'model.json', 'policy-table.tsv', 'pure-methods.tsv',
              'lua-pure-bindings.tsv', 'purity-baseline.json'):
        assert (d / f).is_file(), f
    # shared files are not copied (one hand-written policy for every release)
    assert not (d / 'consumers.tsv').exists() and not (d / 'inputs').exists()


@needs_548
def test_548_model_is_not_55():
    """The two models differ where 0765 says 5.5 differs: VP 5.5's Lua `Exe` library is only in the 5.5 model."""
    m55 = (REPO / 'proxy' / 'model' / 'lua.json').read_text(encoding='utf-8')
    m548 = (vp.model_dir({vp.ENV: '5.4.8'}) / 'lua.json').read_text(encoding='utf-8')
    assert 'TryGrowUICommandStream' in m55
    assert 'TryGrowUICommandStream' not in m548
