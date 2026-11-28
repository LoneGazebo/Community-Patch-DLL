"""Which Vox Populi release's DLL pins a build takes (one-off 9087, D286): the build setting C5_VP_RELEASE.

Main's pins are VP 5.5's (deps/dll.lock, deps/i0.lock, the proxy model in proxy/model; ticket 0765). A build for VP
5.4.8 (the 5.4.8 installer of D286) takes the same tools and code with the 5.4.8 pins instead, chosen by one
environment variable read by every builder at start:

    C5_VP_RELEASE   unset, empty or 5.5   main's pins: deps/dll.lock, deps/i0.lock, proxy/model (exactly as before 9087)
                    5.4.8                 deps/vp-5.4.8/dll.lock, deps/vp-5.4.8/i0.lock, proxy/model-vp-5.4.8

Anything else is refused (VpReleaseError naming the values): a typo never builds the wrong pins. The model folder of a
release holds the files generated from its pin (interfaces.json, slot-proof.json, lua.json, model.json,
policy-table.tsv) and the purity lists audited at it (pure-methods.tsv, lua-pure-bindings.tsv, purity-baseline.json);
the hand-written policy (proxy/model/consumers.tsv) and the model chain's fixed data (proxy/model/inputs/) are shared
by every release and stay in proxy/model.

The C++ side does not read this setting: a source file that differs between releases tests the DLL source it is built
against (proxy/build_proxy.py dll_source_defines: VP64_DLL_NO_EXE_TABLE when the DLL has no Lua `Exe` table, as VP
5.4.8's), so a 5.5 build compiles exactly what it compiled before.

    python -I tools/x64-dll/vp_release.py     prints the release in force and its paths
"""
from __future__ import annotations

import os
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
ENV = 'C5_VP_RELEASE'
DEFAULT = '5.5'
# release -> (deps folder relative to the repository, proxy model folder relative to the repository)
RELEASES = {
    '5.5': ('deps', 'proxy/model'),
    '5.4.8': ('deps/vp-5.4.8', 'proxy/model-vp-5.4.8'),
}
SHARED_MODEL_DIR = 'proxy/model'   # consumers.tsv and inputs/: the same for every release


class VpReleaseError(ValueError):
    """C5_VP_RELEASE names no known release; the message is one line."""


def release(env=None) -> str:
    """The VP release in force: C5_VP_RELEASE, default 5.5. Raises VpReleaseError for an unknown value."""
    v = ((os.environ if env is None else env).get(ENV) or '').strip()
    if not v:
        return DEFAULT
    if v not in RELEASES:
        raise VpReleaseError(f'{ENV}={v!r}: not a known Vox Populi release (known: {", ".join(sorted(RELEASES))}; '
                             f'unset = {DEFAULT}, main\'s pins)')
    return v


def is_default(env=None) -> bool:
    return release(env) == DEFAULT


def deps_dir(env=None, repo=None) -> Path:
    """The folder of the release's dll.lock and i0.lock (deps/ for 5.5)."""
    return Path(repo or REPO) / RELEASES[release(env)][0]


def dll_lock(env=None, repo=None) -> Path:
    return deps_dir(env, repo) / 'dll.lock'


def i0_lock(env=None, repo=None) -> Path:
    return deps_dir(env, repo) / 'i0.lock'


def model_dir(env=None, repo=None) -> Path:
    """The release's proxy model folder (proxy/model for 5.5)."""
    return Path(repo or REPO) / RELEASES[release(env)][1]


def model_rel(env=None) -> str:
    """The release's proxy model folder relative to the repository, with forward slashes."""
    return RELEASES[release(env)][1]


def label(env=None) -> str:
    """One line for build logs: the release and where its pins are."""
    r = release(env)
    d, m = RELEASES[r]
    return f'VP {r} ({ENV}): {d}/dll.lock, {d}/i0.lock, {m}'


def main(argv=None) -> int:
    try:
        r = release()
    except VpReleaseError as e:
        print(f'vp_release: {e}', file=sys.stderr)
        return 2
    print(label())
    for k, p in (('dll.lock', dll_lock()), ('i0.lock', i0_lock()), ('model', model_dir())):
        print(f'{k}\t{p}\t{"present" if p.exists() else "MISSING"}')
    return 0 if r else 1


if __name__ == '__main__':
    sys.exit(main())
