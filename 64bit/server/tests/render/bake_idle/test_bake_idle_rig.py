"""Ticket 0749: the idle bakes after a load, wired into the residency source (server/src/render/srv_residency_source.cpp;
the decision in srv_bake_idle.h, its unit test test_bake_idle.py). For a window from a load's first drawn frame, no
background bake starts while the camera moves; at rest, or after the window, the bake-ahead goes on.

The rig of server/tests/render/test_bake_fit.py: render_host_test.exe (the render objects server.exe links), the fake
composite on a hidden desktop, the stand-in baker slowed by render_test_bake_cpu_ms, cameras that look away from the map
(every bake is an idle() one). Needs C5_RENDER_TEST_BUILD and C5R_EXE as every rig test (conftest.py one folder up).
The window is set here by C5_RENDER_IDLE_BAKE_AFTER_LOAD_MS (inherited by the host), whatever the caller's environment.
Ticket 0822: the rest hold (C5_RENDER_IDLE_BAKE_AFTER_LOAD_HOLD_MS, server.cfg render_idle_bake_after_load_hold_ms): the
idle bakes wait at rest too for the hold's length from the window's start; 0 (the default) is 0749's slices.
"""
import threading
import time

import pytest

import renderfx as fx

BAKE_MS = 8.0       # one stand-in bake
BUDGET_MS = 100.0   # one idle slice's budget
AWAY = 50000.0      # camera x far off the map (6 x 6 plots = 384 units)
ENV = "C5_RENDER_IDLE_BAKE_AFTER_LOAD_MS"


@pytest.fixture
def rig(tmp_path, hidden_desktop, built, exe, request):
    r = fx.Rig(tmp_path, hidden_desktop, built, exe, request.node.name[:28].replace("[", "_").replace("]", ""))
    yield r
    r.close()


class Cameras:
    """A camera every 1/hz s on a thread; moving: the view changes with each frame, else the same view every frame."""

    def __init__(self, rig, hz):
        self.rig, self.hz, self.moving = rig, hz, True
        self.stop = threading.Event()
        self.th = threading.Thread(target=self.run, daemon=True)

    def run(self):
        f = 2
        while not self.stop.is_set():
            self.rig.sec.write_camera(fx.synth_camera(frame=f, pan=AWAY + (f % 7 if self.moving else 0)))
            f += 1
            time.sleep(1.0 / self.hz)

    def __enter__(self):
        self.th.start()
        return self

    def __exit__(self, *a):
        self.stop.set()
        self.th.join(5)


def start(rig, **keys):
    rig.sec.write_camera(fx.synth_camera(frame=1, pan=AWAY))
    rig.tap(load_seq=1)
    return rig.start_until(render_tiles="bake", render_baker="standin", render_test_bake_cpu_ms=BAKE_MS,
                           render_bake_budget_ms=BUDGET_MS, render_bake_rate=100000, **keys)


def bakes(rig):
    lines = fx.residency_lines(rig.text())
    return lines[-1]["bakes"] if lines else 0


def test_window_pauses_idle_bakes_while_the_camera_moves(rig, monkeypatch):
    """The default window (60 s): while the camera moves no bake-ahead bake is made; once it rests the bake-ahead ends."""
    monkeypatch.delenv(ENV, raising=False)
    p = start(rig)
    with Cameras(rig, 40.0) as cams:
        rig.wait_log(r"residency: idle bakes after load seq 1: window open for 60000 ms", p=p)
        # the bake-ahead's hold for the first decal set ends 2 s after the field; 4 s more of moving cameras
        rig.wait_log(r"bake-ahead of load 1 resumed", p=p)
        n0 = fx.residency_lines(rig.text())
        time.sleep(4.0)
        moving_bakes = bakes(rig)
        cams.moving = False
        rig.wait_residency(fx.ahead_done, p=p)
    assert rig.stop(p) == 0, rig.stdout()[-2000:]
    text = rig.text()
    assert "residency: idle bakes after a load: on (the default; ticket 0749): for 60000 ms" in text, text[:3000]
    assert n0, text[-3000:]
    assert moving_bakes == 0, (moving_bakes, fx.residency_lines(text)[-3:])
    last = fx.residency_lines(text)[-1]
    assert last["land"] == 36 and last["ahead_done"] == 1 and last["bakes"] >= 36 and last["failed"] == 0, last
    assert not [ln for ln in text.splitlines() if "LOUD" in ln and "ticket 0749" in ln], text[-2000:]


def test_window_off_bakes_while_the_camera_moves(rig, monkeypatch):
    """Negative: with the window 0 (today's slices) the bake-ahead completes while the camera keeps moving."""
    monkeypatch.setenv(ENV, "0")
    p = start(rig)
    with Cameras(rig, 40.0):
        rig.wait_residency(fx.ahead_done, p=p)
    assert rig.stop(p) == 0, rig.stdout()[-2000:]
    text = rig.text()
    assert "residency: idle bakes after a load: off (C5_RENDER_IDLE_BAKE_AFTER_LOAD_MS, a test switch; ticket 0749)" in text, \
        text[:3000]
    assert "window open" not in text, text[-3000:]


def test_short_window_closes_and_the_bakes_go_on(rig, monkeypatch):
    """A window of 1500 ms: it closes at its end (one line with its counts) and the bake-ahead then completes while the
    camera still moves."""
    monkeypatch.setenv(ENV, "1500")
    p = start(rig)
    with Cameras(rig, 40.0):
        m = rig.wait_log(r"idle bakes after load seq 1: window closed \(its end\) after (\d+) ms: (\d+) of (\d+) idle slices",
                         p=p)
        rig.wait_residency(fx.ahead_done, p=p)
    assert rig.stop(p) == 0, rig.stdout()[-2000:]
    after, capped, calls = int(m.group(1)), int(m.group(2)), int(m.group(3))
    assert 1500 <= after < 5000 and calls >= 1 and 1 <= capped <= calls, m.group(0)
    assert "window open for 1500 ms" in rig.text()


def test_server_cfg_key_0_gives_todays_slices_and_wins_over_the_variable(rig, monkeypatch):
    """MC #18268's pin: render_idle_bake_after_load_ms = 0 in server.cfg is off (the slices before 0749: no window, no cap,
    the bake-ahead completes while the camera moves, idle slices made while moving), and it wins over the variable."""
    monkeypatch.setenv(ENV, "60000")
    p = start(rig, render_idle_bake_after_load_ms=0)
    with Cameras(rig, 40.0):
        rig.wait_residency(fx.ahead_done, p=p)
    assert rig.stop(p) == 0, rig.stdout()[-2000:]
    text = rig.text()
    assert "residency: idle bakes after a load: off (render_idle_bake_after_load_ms; ticket 0749): the idle slices as before" \
        in text, text[:3000]
    assert "window open" not in text and "window closed" not in text, text[-3000:]
    last = fx.residency_lines(text)[-1]
    assert last["idle_slices"] >= 1 and last["bakes"] >= 36, last


def test_server_cfg_keys_set_the_window_and_the_cap(rig, monkeypatch):
    """render_idle_bake_after_load_ms and render_idle_bake_after_load_cap_ms in server.cfg: the init line names them; a
    1500-ms window with a 1-ms cap closes at its end."""
    monkeypatch.delenv(ENV, raising=False)
    monkeypatch.delenv("C5_RENDER_IDLE_BAKE_AFTER_LOAD_CAP_MS", raising=False)
    p = start(rig, render_idle_bake_after_load_ms=1500, render_idle_bake_after_load_cap_ms=1)
    with Cameras(rig, 40.0):
        rig.wait_log(r"idle bakes after load seq 1: window closed \(its end\)", p=p)
    assert rig.stop(p) == 0, rig.stdout()[-2000:]
    assert ("residency: idle bakes after a load: on (render_idle_bake_after_load_ms; ticket 0749): for 1500 ms from a load's "
            "first drawn frame an idle slice gets at most 1.0 ms while the camera moves") in rig.text(), rig.text()[:3000]


HOLD = "C5_RENDER_IDLE_BAKE_AFTER_LOAD_HOLD_MS"   # ticket 0822: the rest hold


def test_rest_hold_pauses_idle_bakes_at_rest_then_the_bake_ahead_ends(rig, monkeypatch):
    """Ticket 0822: a 4000-ms rest hold with a still camera: no bake-ahead bake in the hold (at rest), its end is one line
    with its held count, then the bake-ahead completes with the camera still still."""
    monkeypatch.delenv(ENV, raising=False)
    monkeypatch.setenv(HOLD, "4000")
    p = start(rig)
    rig.wait_log(r"residency: idle bakes after load seq 1: window open for 60000 ms", p=p)
    m = rig.wait_log(r"idle bakes after load seq 1: rest hold ended after (\d+) ms: (\d+) idle slices held at rest", p=p)
    rig.wait_residency(fx.ahead_done, p=p)
    assert rig.stop(p) == 0, rig.stdout()[-2000:]
    text = rig.text()
    assert ("residency: idle bakes after a load: rest hold on (C5_RENDER_IDLE_BAKE_AFTER_LOAD_HOLD_MS, a test switch; "
            "ticket 0822): for 4000 ms from the window's start an idle slice gets at most 0.0 ms at rest too") in text, text[:3000]
    after, held = int(m.group(1)), int(m.group(2))
    assert 4000 <= after < 8000 and held >= 1, m.group(0)
    # the residency lines written between the window's open and the hold's end: no bake-ahead bake was added in them
    i0 = text.index("window open for 60000 ms")
    i1 = text.index("rest hold ended after")
    inside = fx.residency_lines(text[i0:i1])
    assert len(inside) >= 2, inside
    assert inside[-1]["bakes"] == inside[0]["bakes"], (inside[0], inside[-1])
    last = fx.residency_lines(text)[-1]
    assert last["land"] == 36 and last["ahead_done"] == 1 and last["bakes"] >= 36 and last["failed"] == 0, last
    assert not [ln for ln in text.splitlines() if "LOUD" in ln and "ticket 0749" in ln], text[-2000:]


def test_rest_hold_off_by_default(rig, monkeypatch):
    """Negative (0 = 0749's slices): no hold variable or key: the init line says off, no hold line, the bake-ahead completes
    at rest."""
    monkeypatch.delenv(ENV, raising=False)
    monkeypatch.delenv(HOLD, raising=False)
    p = start(rig)
    rig.wait_residency(fx.ahead_done, p=p)
    assert rig.stop(p) == 0, rig.stdout()[-2000:]
    text = rig.text()
    assert "residency: idle bakes after a load: rest hold off (the default; ticket 0822)" in text, text[:3000]
    assert "rest hold ended" not in text and "held at rest" not in text, text[-3000:]


def test_server_cfg_hold_key_wins_over_the_variable(rig, monkeypatch):
    """render_idle_bake_after_load_hold_ms in server.cfg: the init line names it, and 0 there wins over the variable."""
    monkeypatch.delenv(ENV, raising=False)
    monkeypatch.setenv(HOLD, "60000")
    p = start(rig, render_idle_bake_after_load_hold_ms=0)
    rig.wait_residency(fx.ahead_done, p=p)
    assert rig.stop(p) == 0, rig.stdout()[-2000:]
    text = rig.text()
    assert "residency: idle bakes after a load: rest hold off (render_idle_bake_after_load_hold_ms; ticket 0822)" in text, \
        text[:3000]


def test_server_cfg_hold_key_sets_the_hold(rig, monkeypatch):
    """render_idle_bake_after_load_hold_ms = 1500: the init line names the key and the hold ends after 1500 ms."""
    monkeypatch.delenv(ENV, raising=False)
    monkeypatch.delenv(HOLD, raising=False)
    p = start(rig, render_idle_bake_after_load_hold_ms=1500)
    rig.wait_log(r"idle bakes after load seq 1: rest hold ended after", p=p)
    assert rig.stop(p) == 0, rig.stdout()[-2000:]
    assert ("residency: idle bakes after a load: rest hold on (render_idle_bake_after_load_hold_ms; ticket 0822): for 1500 ms"
            in rig.text()), rig.text()[:3000]


def test_a_bad_hold_value_is_named_and_the_hold_stays_off(rig, monkeypatch):
    """Negative: a value the hold variable cannot take: one LOUD line naming it, the hold off."""
    monkeypatch.delenv(ENV, raising=False)
    monkeypatch.setenv(HOLD, "1.5")
    p = start(rig)
    rig.wait_log(r"residency: idle bakes after a load: rest hold off \(the default; ticket 0822\)", p=p)
    assert rig.stop(p) == 0, rig.stdout()[-2000:]
    assert "LOUD: residency: idle bakes after a load: C5_RENDER_IDLE_BAKE_AFTER_LOAD_HOLD_MS: not a value it can take" \
        in rig.text()


@pytest.mark.parametrize("key,value", [("render_idle_bake_after_load_ms", "3600001"), ("render_idle_bake_after_load_ms", "-1"),
                                       ("render_idle_bake_after_load_ms", "1.5"), ("render_idle_bake_after_load_cap_ms", "101"),
                                       ("render_idle_bake_after_load_cap_ms", "x"),
                                       ("render_idle_bake_after_load_hold_ms", "3600001"),
                                       ("render_idle_bake_after_load_hold_ms", "1.5")])
def test_server_cfg_key_out_of_range_is_refused(rig, key, value):
    """Negative: a value the key cannot take refuses the configuration (exit 2, the result line names the key), as every
    malformed render_* key."""
    p = rig.start(seconds=1, **{key: value})
    assert rig.finish(p) == 2
    assert "result: config refused: %s=%s: " % (key, value) in rig.stdout(), rig.stdout()


def test_a_bad_value_is_named_and_the_default_stays(rig, monkeypatch):
    """A value the variable cannot take: one LOUD line naming it, and the default window."""
    monkeypatch.setenv(ENV, "abc")
    p = start(rig)
    rig.wait_log(r"residency: idle bakes after a load: on \(the default; ticket 0749\): for 60000 ms", p=p)
    assert rig.stop(p) == 0, rig.stdout()[-2000:]
    assert "LOUD: residency: idle bakes after a load: C5_RENDER_IDLE_BAKE_AFTER_LOAD_MS: not a value it can take" in rig.text()
