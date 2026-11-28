"""Offline test of the proxy's orderly thread stop (ticket 0812): proxy/src/proxy_thread_stop.h in a DLL that a host
loads and frees with FreeLibrary, as the EXE does the proxy. No game is started; nothing of the EXE is read.

    python -I proxy/tests/thread_stop/test_thread_stop.py --scratch <empty or new dir> [-v]

Builds thread_stop_test.cpp twice with the proxy's toolchain (clang-cl -m32 in the VS 2008 environment, VC9 headers,
/MD as the proxy DLL): the DLL (TS_DLL) and the host; then runs each case of the host in its own process:
  orderly  Stop before the loader lock joins the thread; the detach finds nothing
  detach   Stop under the loader lock: the thread leaves by ExitThread, seen out of the image; the host lives on
  race     300 load/unload cycles of a worker with no wait between ticks, stopped under the loader lock: no crash
  parked   a thread held inside its work, under the loader lock: left suspended after the bound, one LOUD line
  pinned   the same before the loader lock: the image pinned, one LOUD line; FreeLibrary keeps it mapped and a second
           LoadLibrary returns it without an attach
  returns  negative control: a thread that ends by returning (the old form) is never called out of the image
Exit code 0 when every check passes. Outputs only under --scratch. Python 3 standard library only.
"""
import argparse
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[2]
sys.path.insert(0, str(REPO / 'proxy' / 'gen'))
import toolchain as tc  # noqa: E402
from repo_path import inside_repo  # noqa: E402  proxy/gen/repo_path.py (ticket 0830)

SRC = REPO / 'proxy' / 'src'
CASES = ['orderly', 'detach', 'race', 'parked', 'pinned', 'returns']
RESULTS = []


def check(name, ok, detail=''):
    RESULTS.append((name, bool(ok)))
    print(('ok   ' if ok else 'FAIL ') + name + (('  [' + detail + ']') if detail and not ok else ''))
    return ok


def build(d):
    common = [tc.CLANG, '-m32', '/MD', '/O2', '/EHsc', '-Wno-everything', '-fuse-ld=lld', '/I' + str(SRC)]
    src = str(HERE / 'thread_stop_test.cpp')
    dll = d / 'thread_stop_test.dll'
    exe = d / 'thread_stop_host.exe'
    a = tc.run_in_env('x86', common + ['/DTS_DLL', '/LD', src, '/Fe' + str(dll), '/Fo' + str(d / 'ts_dll.obj')], cwd=str(d))
    b = tc.run_in_env('x86', common + [src, '/Fe' + str(exe), '/Fo' + str(d / 'ts_host.obj')], cwd=str(d))
    ok = check('built with the proxy toolchain (clang-cl -m32, VC9 headers, /MD): the DLL and the host',
               a.returncode == 0 and b.returncode == 0 and dll.exists() and exe.exists(),
               (a.stdout + a.stderr + b.stdout + b.stderr)[-3000:])
    return (dll, exe) if ok else (None, None)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--scratch', type=Path, required=True)
    ap.add_argument('-v', action='store_true')
    args = ap.parse_args()
    d = args.scratch.resolve()
    if inside_repo(d):   # tickets 0829, 0830: resolved paths, a parent test, not a prefix
        print('test_thread_stop: --scratch must be outside the repository')
        return 2
    d.mkdir(parents=True, exist_ok=True)
    dll, exe = build(d)
    if dll:
        for c in CASES:
            try:
                cp = subprocess.run([str(exe), c, str(dll)], capture_output=True, text=True, errors='replace', cwd=str(d),
                                    timeout=120)
                out, code = cp.stdout + cp.stderr, cp.returncode
            except subprocess.TimeoutExpired:
                out, code = '(timed out after 120 s: a hang)', -1
            if args.v or code != 0:
                for ln in out.splitlines():
                    print('    ' + ln)
            check('case %s: exit 0 and PASS' % c, code == 0 and ('thread_stop_host: PASS ' + c) in out,
                  'exit %d; %s' % (code, out[-1500:]))
    passed = sum(1 for _, ok in RESULTS if ok)
    print('test_thread_stop: %d/%d passed' % (passed, len(RESULTS)))
    return 0 if passed == len(RESULTS) else 1


if __name__ == '__main__':
    sys.exit(main())
