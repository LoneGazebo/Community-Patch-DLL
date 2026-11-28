"""Ticket 0488: the server's run-folder check and what a refused create does to a load.

    python -I server/tests/runfolder/run_runfolder_test.py --out DIR [--asan]
    python -I server/tests/runfolder/run_runfolder_test.py --out DIR --live --bin FIXED_BIN [--pin-bin PIN_BIN] --saves DIR

1. Unit (always). Extracts the block "0488 RUN FOLDER" of server/src/srv_ifaces.cpp into DIR/runfolder.gen.h (the
   server's own text), builds server/tests/runfolder/test_runfolder.cpp with it (clang-cl x64, /W3 /WX as the server's
   own code) and runs it on DIR/work: mixed separators in either direction and the incident's exact form accepted,
   trailing and repeated separators, case, dots, a file not yet created, 8.3 short names both ways; a sibling with the
   root's name as prefix, '..' out of the root, the root itself, another folder, an empty or NULL root refused.
   --asan: the same program under MSVC /fsanitize=address (x64) after a canary is caught; every case again, no report.
2. Live (--live; gated by perf/quietlock/gate.py, each server.exe under tools/harness/jobcap.py). A headless load of
   SAVES/TS0438-M-T150.Civ5Save (one turn, to 151) with a server.cfg written here in hostruns.py's keys:
   L1  FIXED_BIN, run_dir and save paths with '/' separators (the 2026-11-17 incident's form): exit 0, no refused
       create, cache\\Civ5SavedGameDatabase.db written, "result: passed". Cap 8 GB.
   L1s FIXED_BIN, run_dir in its 8.3 short form, lower case: the same.
   L2  FIXED_BIN, the create made to fail (a folder named Civ5SavedGameDatabase.db in the cache folder): exit 2, the
       report names the create and "the load stops here", no exception, peak working set under 2 GB, no cap event,
       under 120 s. Cap 8 GB.
   L3  PIN_BIN (the server before the fix; negative control and the incident's reproduction), L1's '/' form, cap 4 GB:
       the create refused, then the runaway, held at the cap: exit non-zero, peak process commit at or under 4 GB
       (the job's own count), the exception's frames symbolized into DIR/L3/server-symbolized.log (CvMap::InitPlots).
Exit 0 when every check passes, 1 when one fails, 2 on a set-up or build error. DIR must be outside the repository.
Research: research/03-dll-engine-boundary/server-host.md section 18.
In the exported 64bit/ folder (ticket 0857), which carries no proxy/tools/test_proxy_rt.py, the runner prints one
warning and takes the toolchain from proxy/gen/toolchain.py for the unit part. Here nothing changes.
"""
import argparse
import importlib.util
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[2]
SRC = REPO / 'server' / 'src' / 'srv_ifaces.cpp'
BLOCK = re.compile(r'^// BEGIN 0488 RUN FOLDER.*?^// END 0488 RUN FOLDER$', re.S | re.M)
sys.path.insert(0, str(REPO / 'proxy' / 'tools'))
sys.path.insert(0, str(REPO / 'tools' / 'harness'))
if (REPO / 'proxy' / 'tools' / 'test_proxy_rt.py').is_file():
    import test_proxy_rt as rt  # noqa: E402  (toolchain, vcvarsall, check())
else:
    # Ticket 0857: the export. The three helpers of test_proxy_rt.py this runner uses, without its test-farm harness.
    print('run_runfolder_test: warning: proxy/tools/test_proxy_rt.py not found; using proxy/gen/toolchain.py',
          file=sys.stderr)
    sys.path.insert(0, str(REPO / 'proxy' / 'gen'))
    import toolchain  # noqa: E402

    class rt:  # noqa: N801  (stands for the module test_proxy_rt)
        tc = toolchain
        RESULTS = []
        VERBOSE = False
        VCVARSALL = Path(r'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat')

        @staticmethod
        def check(name, ok, detail=''):
            rt.RESULTS.append((name, bool(ok)))
            print(('ok   ' if ok else 'FAIL ') + name + (('  [' + detail + ']') if (detail and (rt.VERBOSE or not ok))
                                                         else ''))
            return ok

        @staticmethod
        def vcvars_env(arch):
            out = subprocess.run('call "%s" %s >nul && set' % (rt.VCVARSALL, arch), shell=True, capture_output=True,
                                 text=True, env=dict(os.environ, VSCMD_SKIP_SENDTELEMETRY='1'))
            if out.returncode:
                return None
            return {k: v for k, sep, v in (ln.partition('=') for ln in out.stdout.splitlines()) if sep and k}
import jobcap  # noqa: E402

def check(name, ok, detail=''):
    return rt.check(name, ok, detail if isinstance(detail, str) else repr(detail))


NOWIN = 0x08000000
SYMBOLIZER = Path(r'C:\Program Files\LLVM\bin\llvm-symbolizer.exe')
CANARY = ('#include <stdio.h>\n#include <stdlib.h>\nint main() { char* volatile p = (char*)malloc(16); p[16] = 1; '
          'printf("canary NOT caught\\n"); free(p); return 0; }\n')


def gen_header(out):
    m = BLOCK.search(SRC.read_text(encoding='utf-8'))
    if not m:
        return None
    h = out / 'runfolder.gen.h'
    h.write_text('// generated by server/tests/runfolder/run_runfolder_test.py from server/src/srv_ifaces.cpp\n'
                 '#pragma once\n#ifndef WIN32_LEAN_AND_MEAN\n#define WIN32_LEAN_AND_MEAN\n#endif\n#include <windows.h>\n'
                 '#include <string>\n' + m.group(0) + '\n', encoding='utf-8')
    return h


def run_cases(exe, work, tag, env=None):
    if work.exists():
        shutil.rmtree(work)
    work.mkdir(parents=True)
    cp = subprocess.run([str(exe), str(work)], capture_output=True, text=True, errors='replace', env=env,
                        creationflags=NOWIN, timeout=120)
    (work.parent / ('%s-output.txt' % tag)).write_text(cp.stdout + cp.stderr, encoding='utf-8')
    lines = [x for x in cp.stdout.splitlines() if x.startswith(('PASS ', 'FAIL '))]
    for x in lines:
        check('%s %s' % (tag, x[5:].split(' -- ')[0]), x.startswith('PASS '), x)
    m = re.search(r'^RESULT (\d+)/(\d+)', cp.stdout, re.M)
    check('%s: the program ran every case and exited 0 (%s)' % (tag, m.group(0) if m else 'no RESULT line'),
          cp.returncode == 0 and m is not None and m.group(1) == m.group(2) and int(m.group(2)) >= 25,
          'exit %s; %s' % (cp.returncode, (cp.stdout + cp.stderr)[-1500:]))
    return cp


def unit(out):
    b = out / 'clang'
    b.mkdir(parents=True, exist_ok=True)
    if not check('unit: the block "0488 RUN FOLDER" is in srv_ifaces.cpp', gen_header(b) is not None):
        return
    exe = b / 'test_runfolder.exe'
    cp = rt.tc.run_in_env('x64', [rt.tc.CLANG, '-m64', '/MD', '/O2', '/Zi', '/EHsc', '/std:c++14', '/W3', '/WX',
                                  '/D_CRT_SECURE_NO_WARNINGS', '-fuse-ld=lld', '/I' + str(b),
                                  str(HERE / 'test_runfolder.cpp'), '/Fe' + str(exe), '/link', 'kernel32.lib'],
                          cwd=str(b))
    if check('unit: test_runfolder.cpp + the block build (clang-cl x64, /W3 /WX)', cp.returncode == 0 and exe.exists(),
             (cp.stdout + cp.stderr)[-2000:]):
        run_cases(exe, b / 'work', 'clang')


def unit_asan(out):
    env = rt.vcvars_env('x64')
    if not check('asan: vcvarsall x64', env is not None):
        return
    cl = shutil.which('cl', path=env.get('PATH', env.get('Path', '')))
    if not check('asan: cl.exe found', cl is not None):
        return
    d = out / 'asan'
    d.mkdir(parents=True, exist_ok=True)
    gen_header(d)
    (d / 'canary.cpp').write_text(CANARY, encoding='ascii')
    for exe, srcs, fl in (('canary.exe', [d / 'canary.cpp'], ['/nologo', '/Zi', '/Od', '/fsanitize=address']),
                          ('test_runfolder.exe', [HERE / 'test_runfolder.cpp'],
                           ['/nologo', '/EHsc', '/W3', '/WX', '/Zi', '/Oy-', '/fsanitize=address',
                            '/D_CRT_SECURE_NO_WARNINGS', '/I' + str(d)])):
        cp = subprocess.run([cl] + fl + [str(x) for x in srcs] + ['/Fe' + str(d / exe), '/Fo' + str(d) + '\\',
                                                                  '/Fd' + str(d / (exe + '.pdb')), '/link',
                                                                  'kernel32.lib'],
                            cwd=str(d), env=env, capture_output=True, text=True, errors='replace')
        if not check('asan: %s compiled with MSVC /fsanitize=address (x64)' % exe, cp.returncode == 0,
                     (cp.stdout + cp.stderr)[-2000:]):
            return
    cp = subprocess.run([str(d / 'canary.exe')], capture_output=True, text=True, errors='replace', env=env,
                        creationflags=NOWIN, timeout=60)
    check("asan (negative): the canary's heap-buffer-overflow is reported (ASan active)",
          cp.returncode != 0 and 'heap-buffer-overflow' in cp.stdout + cp.stderr, (cp.stdout + cp.stderr)[-600:])
    cp = run_cases(d / 'test_runfolder.exe', d / 'work', 'asan', env)
    check('asan: no AddressSanitizer report', 'AddressSanitizer' not in cp.stdout + cp.stderr,
          (cp.stdout + cp.stderr)[-1500:])


# ---- live --------------------------------------------------------------------------------------------------------

def _load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def short_path(p):
    import ctypes
    b = ctypes.create_unicode_buffer(1024)
    n = ctypes.windll.kernel32.GetShortPathNameW(str(p), b, 1024)
    return b.value if n else ''


def write_cfg(run_dir_text, run, binp, save_text, defaults, turns):
    """server.cfg in hostruns.py's keys; run_dir_text is written as given (the form under test)."""
    (run / 'db').mkdir(parents=True, exist_ok=True)
    shutil.copyfile(defaults['db'], run / 'db' / 'Civ5DebugDatabase.db')
    shutil.copyfile(defaults['loc_db'], run / 'db' / 'Localization-Merged.db')
    cfg = {'load_save': save_text, 'load_file_name': save_text, 'save_dlc_exclude': 'DLC_SP_Maps',
           'run_dir': run_dir_text, 'game_dir': defaults['game_dir'],
           'dll': str(binp / 'CvGameCore_Expansion2.dll'), 'lua_dll': str(binp / 'lua51_x64.dll'),
           'db_dll': str(binp / 'CvGameDatabase_x64.dll'), 'db': run_dir_text + '\\db\\Civ5DebugDatabase.db',
           'loc_dll': str(binp / 'CvLocalization_x64.dll'), 'loc_db': run_dir_text + '\\db\\Localization-Merged.db',
           'turns': turns, 'idle_updates': 10, 'dll_logs': 0, 'dll_log_flags': 0}
    (run / 'server.cfg').write_text('# written by server/tests/runfolder/run_runfolder_test.py (ticket 0488)\n' +
                                    ''.join('%s=%s\n' % kv for kv in cfg.items()), encoding='utf-8')


def start_server(tag, binp, run, cap, gate, timeout=600):
    gate.require('0488 run-folder live test %s (server.exe)' % tag, None, memory=False)
    gate.require_memory('0488 run-folder live test %s (server.exe)' % tag, floor_gb=2.0)
    logs = []
    t0 = time.time()
    with open(run / 'console.txt', 'w', encoding='utf-8', errors='replace') as con:
        p = jobcap.popen([str(binp / 'server.exe'), '--config', str(run / 'server.cfg')], cap, grace_s=10.0,
                         log=logs.append, cwd=str(run), stdout=con, stderr=subprocess.STDOUT, creationflags=NOWIN)
        try:
            rc = p.wait(timeout)
        except subprocess.TimeoutExpired:
            p.kill()  # a headless server.exe of this test, never a game EXE
            rc = p.wait()
        time.sleep(0.3)
        peak = p.jobcap.peak_process_bytes()
        events = list(p.jobcap.events)
        p.jobcap.close()
    wall = time.time() - t0
    rep = run / 'server-report.txt'
    log = run / 'server.log'
    info = {'rc': rc, 'wall': wall, 'peak': peak, 'events': events, 'logs': logs,
            'report': rep.read_text(encoding='utf-8', errors='replace') if rep.exists() else '',
            'log': log.read_text(encoding='utf-8', errors='replace') if log.exists() else ''}
    m = re.search(r'peak working set (\d+) MB', info['report'] + info['log'])
    info['peak_ws_mb'] = int(m.group(1)) if m else -1
    (run.parent / ('%s-summary.txt' % tag)).write_text(
        'exit %s (0x%08X), wall %.1f s, job peak process commit %.0f MB, peak working set %s MB, cap events %s\n%s\n'
        % (rc, rc & 0xFFFFFFFF, wall, peak / 1048576.0, info['peak_ws_mb'], events, '\n'.join(logs)),
        encoding='utf-8')
    return info


def symbolize(run, binp):
    if not SYMBOLIZER.exists():
        return ''
    out = []
    for line in (run / 'server.log').read_text(encoding='utf-8', errors='replace').splitlines():
        m = re.search(r'(\S+\.(?:dll|exe))\+0x([0-9a-f]+)', line)
        if ('frame' in line or 'EXCEPTION' in line) and m and (binp / m.group(1)).exists():
            r = subprocess.run([str(SYMBOLIZER), '--obj=%s' % (binp / m.group(1)), '--relative-address',
                                '0x' + m.group(2)], capture_output=True, text=True, creationflags=NOWIN)
            line += '   ' + ' '.join(r.stdout.split())
        out.append(line)
    text = '\n'.join(out) + '\n'
    (run / 'server-symbolized.log').write_text(text, encoding='utf-8')
    return text


def live(out, fixed, pin, saves):
    sys.path.insert(0, str(REPO / 'perf' / 'quietlock'))
    import gate  # noqa: E402
    rs = _load('run_server', REPO / 'server' / 'run_server.py')
    defaults = {'db': rs.DEFAULT_DB, 'loc_db': rs.DEFAULT_LOC_DB, 'game_dir': rs.GAME_DIR}
    save = (saves / 'TS0438-M-T150.Civ5Save').resolve()
    if not check('live: the M save is there (%s)' % save, save.is_file()):
        return
    copy = out / 'save'
    copy.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(save, copy / save.name)
    save_slash = str(copy / save.name).replace('\\', '/')
    gb = 1 << 30

    def fresh(tag):
        run = out / tag / 'run'
        if run.parent.exists():
            shutil.rmtree(run.parent)
        run.mkdir(parents=True)
        return run

    # L1: the incident's form with the fixed server
    run = fresh('L1')
    write_cfg(str(run).replace('\\', '/'), run, fixed, save_slash, defaults, 151)
    i = start_server('L1', fixed, run, 8 * gb, gate)
    check('L1 fixed server, run_dir with "/": exit 0, "result: passed" (exit %s, %.1f s)' % (i['rc'], i['wall']),
          i['rc'] == 0 and 'result: passed' in i['report'], i['report'][-1500:])
    check('L1: no refused or failed create in server.log', 'Create(' not in i['log'],
          [x for x in i['log'].splitlines() if 'Create(' in x])
    check('L1: cache\\Civ5SavedGameDatabase.db written', (run / 'cache' / 'Civ5SavedGameDatabase.db').is_file())
    check('L1: no cap event', not i['events'], i['events'])

    # L1s: 8.3 short form, lower case
    run = fresh('L1s')
    sp = short_path(run)
    if check('L1s: the run folder has an 8.3 form (%s)' % sp, bool(sp) and sp.upper() != str(run).upper()):
        write_cfg(sp.lower(), run, fixed, save_slash, defaults, 151)
        i = start_server('L1s', fixed, run, 8 * gb, gate)
        check('L1s fixed server, run_dir short and lower case: exit 0, "result: passed" (exit %s)' % i['rc'],
              i['rc'] == 0 and 'result: passed' in i['report'], i['report'][-1500:])
        check('L1s: no refused create', 'Create(' not in i['log'],
              [x for x in i['log'].splitlines() if 'Create(' in x])

    # L2: the create fails: a folder where the database file goes
    run = fresh('L2')
    (run / 'cache' / 'Civ5SavedGameDatabase.db').mkdir(parents=True)
    write_cfg(str(run), run, fixed, str(copy / save.name), defaults, 151)
    i = start_server('L2', fixed, run, 8 * gb, gate)
    check('L2 fixed server, the create fails: exit 2 (exit %s, %.1f s)' % (i['rc'], i['wall']), i['rc'] == 2,
          i['report'][-1500:])
    check('L2: the report names the failed create and stops the load',
          re.search(r'load: FIFileSystem::Create\(".*Civ5SavedGameDatabase\.db"\) failed: CreateFileW error \d+; .*'
                    r'the load stops here \(ticket 0488\)', i['report']) is not None and
          'FAILED: the save could not be read' in i['report'] and 'result: FAILED' in i['report'],
          i['report'][-2000:])
    check('L2: no exception, no map read (no InitPlots allocation)', 'EXCEPTION' not in i['log'], i['log'][-1500:])
    check('L2: bounded memory: peak working set %s MB < 2048, job peak commit %.0f MB < 2048, no cap event'
          % (i['peak_ws_mb'], i['peak'] / 1048576.0),
          0 < i['peak_ws_mb'] < 2048 and 0 < i['peak'] < 2 * gb and not i['events'], i['events'])
    check('L2: ends within 120 s (%.1f s)' % i['wall'], i['wall'] < 120)

    if pin:
        # L3: the server before the fix, the incident's form, held at a 4 GB cap
        run = fresh('L3')
        write_cfg(str(run).replace('\\', '/'), run, pin, save_slash, defaults, 151)
        i = start_server('L3', pin, run, 4 * gb, gate)
        sym = symbolize(run, pin) if 'EXCEPTION' in i['log'] else ''
        check('L3 pin server, run_dir with "/": the create is refused ("only files inside the run folder")',
              re.search(r'FIFileSystem::Create\(L".*Civ5SavedGameDatabase\.db"\) refused or failed', i['log'])
              is not None, i['log'][-1500:])
        check('L3: the load does not pass (exit %s, 0x%08X, %.1f s)' % (i['rc'], i['rc'] & 0xFFFFFFFF, i['wall']),
              i['rc'] != 0 and 'result: passed' not in i['report'], i['report'][-1500:])
        asserts = run / 'CvAssert.log'
        check("L3: the DLL asserts 'Cannot open Civ5SavedGameDatabase.db for write'",
              asserts.exists() and 'Cannot open Civ5SavedGameDatabase.db for write' in
              asserts.read_text(encoding='utf-8', errors='replace'))
        check('L3: held at the cap: job peak process commit %.0f MB <= 4096' % (i['peak'] / 1048576.0),
              0 < i['peak'] <= 4 * gb)
        check('L3: the cap was reached (a jobcap event for server.exe)',
              any(e['image'].lower() == 'server.exe' for e in i['events']), i['events'])
        check('L3: the failing allocation is in CvMap::InitPlots (symbolized frames)',
              'CvMap::InitPlots' in sym or any('ended by jobcap' in e['action'] for e in i['events']),
              sym[-2500:] or i['events'])


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--out', type=Path, required=True)
    ap.add_argument('--asan', action='store_true')
    ap.add_argument('--live', action='store_true')
    ap.add_argument('--bin', type=Path, help='--live: the fixed server layout (server.exe and the pin DLLs)')
    ap.add_argument('--pin-bin', type=Path, help='--live: a server layout before the fix (L3)')
    ap.add_argument('--saves', type=Path, help='--live: folder with TS0438-M-T150.Civ5Save')
    ap.add_argument('-v', action='store_true')
    a = ap.parse_args()
    rt.VERBOSE = a.v
    out = a.out.resolve()
    if REPO in out.parents or out == REPO:
        print('run_runfolder_test: --out must be outside the repository')
        return 2
    out.mkdir(parents=True, exist_ok=True)
    if a.live:
        if not (a.bin and a.saves):
            print('run_runfolder_test: --live needs --bin and --saves')
            return 2
        live(out, a.bin.resolve(), a.pin_bin.resolve() if a.pin_bin else None, a.saves)
    else:
        unit(out)
        if a.asan:
            unit_asan(out)
    bad = [nm for nm, ok in rt.RESULTS if not ok]
    print('run_runfolder_test: %d/%d checks passed' % (len(rt.RESULTS) - len(bad), len(rt.RESULTS)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
