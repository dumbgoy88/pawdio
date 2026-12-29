#!/usr/bin/env python3
"""End-to-end audio tests: play known signals, record the virtual device, measure.

Run through tests/sandbox.sh. `test_audio.py [name-filter...]` runs a subset, so groups
can run in parallel sandboxes.
"""
import copy, sys
from lab import *

ENGINE = os.environ.get("PAWDIO_ENGINE", "build/pawdio-engine")
OUT51 = ["FL", "FR", "FC", "LFE", "RL", "RR"]
engine = None


def bus(method, *args):
    cmd = ["gdbus", "call", "--session", "-d", "org.pawdio.Engine", "-o", "/Engine", "-m", "org.pawdio.Engine." + method, *args]
    r = subprocess.run(cmd, capture_output=True, text=True)
    return r.stdout.strip() if r.returncode == 0 else None


def status():
    s = bus("Status")
    return json.loads(s[2:-3].replace("\\'", "'")) if s else {}


def start_engine(**env):
    global engine
    env = {**os.environ, "LADSPA_PATH": os.path.abspath("build") + ":/usr/lib/ladspa", **env}
    engine = subprocess.Popen([ENGINE], env=env, stderr=open(os.environ["PAWDIO_SANDBOX"] + "/engine.log", "a"))
    wait_for(lambda: status().get("connected") and status().get("defaultSink"), what="engine")


def stop_engine():
    global engine
    if engine:
        engine.terminate(); rc = engine.wait(5); engine = None; assert rc == 0, f"the engine exited with {rc}"


def fx(type_, **params):
    return {"type": type_, "enabled": True, "params": params}


def apply(output=None, sink="test_surround51", **top):
    cfg = {"outputs": {sink: output} if output is not None else {}, **top}
    bus("Apply", json.dumps(cfg))
    if output is not None:
        time.sleep(0.1)
        wait_for(lambda: status().get("active") or status().get("error"), what="chain")
        time.sleep(0.6)  # old generation gone, targets settled
    else:
        time.sleep(0.6)


def near(got, want, tol, what):
    got, want = np.atleast_1d(got), np.atleast_1d(want)
    assert np.all(np.abs(got - want) <= tol), f"{what}: got {np.round(got, 2)}, wanted {np.round(want, 2)} ± {tol} dB"


def silent(got, what, below=-60):
    assert np.all(np.asarray(got) < below), f"{what}: expected silence, got {np.round(got, 1)}"


def stereo(l, r=None):
    return np.stack([l, l if r is None else r], 1)


def multi(n, **ch):
    x = np.zeros((len(next(iter(ch.values()))), n), np.float32)
    for k, v in ch.items():
        x[:, OUT51.index(k)] = v
    return x


def set_default(name):
    sh("pactl", "set-default-sink", name); time.sleep(0.4)


# ------------------------------------------------------------ surround

def upmix(mode, **over):
    base = {"mode": mode, "front": 0, "center": -90, "centerExtract": 0, "rear": -90, "separation": 0,
            "rearDelay": 0, "rearCutoff": 20000, "rearInvert": False, "lfe": -90, "crossover": 80}
    return {**base, **over}


def test_surround_rear_only():
    apply({"upmix": upmix("rear", front=-90, rear=0)})
    g = level(through(stereo(tone(1000, 1.2), 0 * tone(1000, 1.2)), "test_surround51", 6), 1000)
    near(g[4], 0, 0.3, "left goes to rear left"); silent(np.delete(g, 4), "other speakers")


def test_surround_extraction_removes_common_signal():
    apply({"upmix": upmix("surround", rear=0, separation=1)})
    mono = level(through(stereo(tone(1000, 1.2)), "test_surround51", 6), 1000)
    silent(mono[4:], "rears with a mono signal", -50); near(mono[:2], 0, 0.3, "fronts")
    side = level(through(stereo(tone(1000, 1.2), -tone(1000, 1.2)), "test_surround51", 6), 1000)
    near(side[4:], 6.02, 0.4, "rears with an opposite-phase signal")


def test_surround_center_extraction():
    apply({"upmix": upmix("cinema", center=0, centerExtract=1)})
    g = level(through(stereo(tone(1000, 1.2)), "test_surround51", 6), 1000)
    near(g[2], 0, 0.3, "center"); silent(g[:2], "fronts after full extraction", -50)


def test_surround_lfe_crossover():
    apply({"upmix": upmix("music", lfe=0, crossover=80)})
    near(level(through(stereo(tone(30, 2)), "test_surround51", 6), 30)[3], 0, 0.6, "30 Hz in the LFE")
    near(level(through(stereo(tone(80, 2)), "test_surround51", 6), 80)[3], -3, 0.7, "crossover point")
    near(level(through(stereo(tone(320, 1.2)), "test_surround51", 6), 320)[3], -48, 2.5, "two octaves above")


def test_surround_native_51_is_untouched():
    apply({"upmix": upmix("cinema", center=-3, centerExtract=.7, rear=-4, separation=.9, rearDelay=20, rearCutoff=7000, lfe=-8)})
    for i, ch in enumerate(OUT51):
        f = 60 if ch == "LFE" else 1000
        g = level(through(multi(6, **{ch: tone(f, 1.0)}), "test_surround51", 6), f)
        near(g[i], 0, 0.3, f"native {ch}"); silent(np.delete(g, i), f"leak from native {ch}")


def test_surround_mixed_playback():
    apply({"upmix": upmix("duplicate", front=0, rear=0)})
    r = Recorder("test_surround51.monitor", 6)
    a = play(stereo(tone(500, 1.5)), name="two-channel")
    b = play(multi(6, RL=tone(2000, 1.5)), name="six-channel")
    a.wait(); b.wait(); time.sleep(.15); x = r.stop()
    near(level(x, 500)[[0, 1, 4, 5]], 0, 0.4, "upmixed stereo")
    g = level(x, 2000); near(g[4], 0, 0.4, "native rear left"); silent(np.delete(g, 4), "native leak")


def test_surround_rear_delay():
    apply({"upmix": upmix("music", rear=0, rearDelay=25)})
    click = np.zeros(48000, np.float32); click[24000] = 0.5
    x = through(stereo(click), "test_surround51", 6)
    d = (np.abs(x[:, 4]).argmax() - np.abs(x[:, 0]).argmax()) / 48
    assert abs(d - 25) < 0.3, f"rear delay {d:.2f} ms, wanted 25"


def test_surround_71():
    set_default("test_surround71")
    apply({"upmix": upmix("duplicate", rear=0)}, sink="test_surround71")
    g = level(through(stereo(tone(1000, 1.2)), "test_surround71", 8), 1000)
    near(g[4:], -3.01, 0.3, "both surround pairs share the level"); near(g[:2], 0, 0.3, "fronts")


def test_surround_matrix():
    m = {"FL": [0, 1], "FR": [1, 0], "FC": [0, 0], "LFE": [0, 0], "RL": [-0.5, 0], "RR": [0, 0]}
    apply({"upmix": {"mode": "matrix", "matrix": m, "rearCutoff": 20000, "rearDelay": 0}})
    g = level(through(stereo(tone(1000, 1.2), 0 * tone(1000, 1.2)), "test_surround51", 6), 1000)
    near(g[[1, 4]], [0, -6.02], 0.3, "custom matrix"); silent(g[[0, 2, 3, 5]], "zeroed cells")


def test_downmix():
    set_default("test_stereo")
    cfg = {"downmix": {"enabled": True, "center": 0, "surround": -6, "lfe": -90, "normalize": False}}
    apply(cfg, sink="test_stereo")
    near(level(through(multi(6, FC=tone(1000, 1.2)), "test_stereo", 2), 1000), 0, 0.3, "center in both")
    g = level(through(multi(6, RL=tone(1000, 1.2)), "test_stereo", 2), 1000)
    near(g[0], -6, 0.3, "rear left in left"); silent(g[1], "rear left in right")
    cfg["downmix"].update(normalize=True, center=-3, surround=-3)
    apply(cfg, sink="test_stereo")
    x = through(multi(6, **{c: tone(1000, 1.2, 0.99) for c in ("FL", "FC", "RL")}), "test_stereo", 2)
    assert np.abs(x).max() <= 1.0, "normalised downmix clipped"
    # stereo is not touched by the downmixer
    near(level(through(stereo(tone(1000, 1.2)), "test_stereo", 2), 1000), 0, 0.3, "stereo on a stereo device")


# ------------------------------------------------------------ speakers

def test_speakers_trim_mute_swap():
    apply({"speakers": {"FL": {"gain": -6}, "FR": {"mute": True}, "RL": {"source": "RR"}, "RR": {"source": "RL"}, "FC": {"gain": 6}}})
    g = lambda c: level(through(multi(6, **{c: tone(1000, 1.0)}), "test_surround51", 6), 1000)
    near(g("FL")[0], -6, 0.3, "trim"); silent(g("FR"), "muted speaker"); near(g("FC")[2], 6, 0.3, "boost")
    rl = g("RL"); near(rl[5], 0, 0.3, "swapped rear"); silent(rl[4], "swapped rear source")


def test_speakers_delay_and_phase():
    apply({"speakers": {"FC": {"delay": 10}, "FR": {"invert": True}}, "protect": False})
    click = np.zeros(48000, np.float32); click[24000] = 0.5
    x = through(multi(6, FL=click, FC=click, FR=click), "test_surround51", 6)
    d = (np.abs(x[:, 2]).argmax() - np.abs(x[:, 0]).argmax()) / 48
    assert abs(d - 10) < 0.05, f"delay {d:.2f}"
    assert x[np.abs(x[:, 1]).argmax(), 1] < -0.4, "phase not inverted"


def test_speakers_bass_redirect():
    apply({"bassRedirect": True, "bassCrossover": 80})
    low = level(through(multi(6, FL=tone(30, 2)), "test_surround51", 6), 30)
    near(low[3], 0, 0.6, "bass moved to the subwoofer"); silent(low[0], "bass left in FL", -30)
    hi = level(through(multi(6, FL=tone(1000, 1)), "test_surround51", 6), 1000)
    near(hi[0], 0, 0.3, "mids stay"); silent(hi[3], "mids in the subwoofer", -60)


# ------------------------------------------------------------ effects

def st(chain, x, f, sink="test_stereo", **kw):
    if status().get("defaultSink") != sink:
        set_default(sink)
    apply({"chain": chain, **kw}, sink=sink)
    return level(through(x, sink, 2), f)


def test_eq_matches_theory():
    bands = [{"type": "peak", "freq": 1000, "gain": 6, "q": 1.41, "ch": "all"}, {"type": "lowshelf", "freq": 100, "gain": -8, "q": .707, "ch": "all"},
             {"type": "highshelf", "freq": 8000, "gain": 5, "q": .707, "ch": "right"}, {"type": "peak", "freq": 1000, "gain": 12, "q": 1, "ch": "all", "on": False}]
    set_default("test_stereo"); apply({"chain": [fx("eq", preamp=-3, bands=bands)]}, sink="test_stereo")
    freqs = [50, 100, 500, 1000, 2000, 8000, 15000]
    want = json.loads(sh("build/pawdio-dsp-probe", json.dumps({"bands": bands, "freqs": freqs})))
    x = through(stereo(sum(tone(f, 2, 0.03) for f in freqs)), "test_stereo", 2)
    for i, f in enumerate(freqs):
        near(level(x, f, 0.03), [want["left"][i] - 3, want["right"][i] - 3], 0.35, f"EQ at {f} Hz")


def test_eq_live_update_keeps_the_chain():
    band = lambda g: [{"type": "peak", "freq": 1000, "gain": g, "q": 1, "ch": "all"}]
    near(st([fx("eq", preamp=0, bands=band(0))], stereo(tone(1000, 1)), 1000), 0, .3, "flat")
    before = {n["id"] for n in nodes() if n["info"]["props"].get("node.name", "").startswith("pawdio.")}
    near(st([fx("eq", preamp=0, bands=band(-9))], stereo(tone(1000, 1)), 1000), -9, .3, "after a live change")
    after = {n["id"] for n in nodes() if n["info"]["props"].get("node.name", "").startswith("pawdio.")}
    assert before == after, "a gain change rebuilt the chain"


def test_effect_simple_gains():
    near(st([fx("preamp", gain=-7)], stereo(tone(1000, 1)), 1000), -7, .3, "preamp")
    near(st([fx("balance", balance=50)], stereo(tone(1000, 1)), 1000), [-6.02, 0], .3, "balance")
    near(st([fx("mono")], stereo(tone(1000, 1), 0 * tone(1000, 1)), 1000), -6.02, .3, "mono")
    near(st([fx("tone", bass=9, treble=-9)], stereo(tone(30, 2)), 30), 9, .6, "bass shelf")


def test_effect_width_crossfeed():
    g = st([fx("widen", width=0)], stereo(tone(1000, 1), 0 * tone(1000, 1)), 1000); near(g, -6.02, .3, "width 0 is mono")
    g = st([fx("widen", width=200)], stereo(tone(1000, 1)), 1000); near(g, 0, .3, "width keeps the centre")
    g = st([fx("crossfeed", level=-8, freq=700, delay=.3)], stereo(tone(100, 1.5), 0 * tone(100, 1.5)), 100)
    assert -11 < g[1] - g[0] < -7, f"crossfeed at 100 Hz: {g}"
    hi = st([fx("crossfeed", level=-8, freq=700, delay=.3)], stereo(tone(8000, 1), 0 * tone(8000, 1)), 8000)
    assert hi[1] - hi[0] < -24, f"crossfeed at 8 kHz: {hi}"


def test_effect_filters():
    near(st([fx("highpass", freq=200, slope=1)], stereo(tone(50, 2)), 50), -48, 3, "24 dB/oct high-pass, two octaves down")
    near(st([fx("lowpass", freq=1000, slope=0)], stereo(tone(4000, 1)), 4000), -24.5, 1.5, "12 dB/oct low-pass, two octaves up")


def test_effect_limiter_and_protection():
    set_default("test_stereo")
    apply({"chain": [fx("preamp", gain=18)], "protect": True}, sink="test_stereo")
    x = through(stereo(tone(1000, 1.5, 0.5)), "test_stereo", 2)
    pk = np.abs(x).max(); assert 0.6 < pk <= 0.98, f"safety limiter let {pk:.3f} through"
    apply({"chain": [fx("limiter", ceiling=-12, release=8, lookahead=5)]}, sink="test_stereo")
    x = through(stereo(tone(1000, 1.5, 0.9)), "test_stereo", 2)
    pk = 20 * np.log10(np.abs(x[len(x) // 3: -len(x) // 3]).max()); assert -14 < pk < -11.3, f"limiter ceiling: {pk:.1f} dB"


def test_effect_compressor_gate():
    c = [fx("compressor", threshold=-30, ratio=4, attack=5, release=50, knee=0, makeup=0)]
    lo = st(c, stereo(tone(1000, 1.5, .01)), 1000) + 20; near(lo, 0, .7, "below the threshold")
    hi = st(c, stereo(tone(1000, 1.5, .5)), 1000)[0] - 13.98; assert -22 < hi < -15, f"4:1 above the threshold: {hi:.1f} dB"
    g = [fx("gate", threshold=-30, reduction=40, attack=2, release=50, hold=0)]
    near(st(g, stereo(tone(1000, 1.5, .5)), 1000) - 13.98, 0, .7, "gate open")
    q = st(g, stereo(tone(1000, 2, .002)), 1000) + 33.98; assert q.max() < -25, f"gate closed: {q}"


def test_effect_agc_loudness():
    a = st([fx("agc", target=-23, max=12, speed=300)], stereo(tone(1000, 8, .02)), 1000); assert (a + 13.98).min() > 6, f"auto gain raised by {a + 13.98}"
    l = st([fx("loudness", amount=20)], stereo(tone(1000, 1.5)), 1000); near(l, 0, 1.5, "loudness keeps 1 kHz")
    b = st([fx("loudness", amount=20)], stereo(tone(50, 2, .02)), 50) + 13.98; assert b.min() > 5, f"loudness bass: {b}"


def test_effect_convolver():
    ir = np.zeros((4800, 2), np.float32); ir[0, 0] = .5; ir[480, 1] = .25
    path = write_wav(os.environ["PAWDIO_SANDBOX"] + "/ir.wav", ir)
    set_default("test_stereo"); apply({"chain": [fx("convolver", file=path, gain=0, mix=100)], "protect": False}, sink="test_stereo")
    click = np.zeros(48000, np.float32); click[24000] = .8
    x = through(stereo(click), "test_stereo", 2)
    l, r = np.abs(x[:, 0]).argmax(), np.abs(x[:, 1]).argmax()
    near(20 * np.log10(np.abs(x).max(axis=0) / .8), [-6.02, -12.04], .3, "impulse gains")
    assert r - l == 480, f"impulse offset {r - l}"


def test_effect_calf_delay():
    for f in (fx("reverb", amount=30, decay=1.5, predelay=0, size=1), fx("delay", time=200, feedback=0, mix=50)):
        set_default("test_stereo"); apply({"chain": [f]}, sink="test_stereo")
        assert not status()["skipped"] and not status()["error"], status()
        x = np.concatenate([tone(1000, .3, .3), np.zeros(24000)])
        y = through(stereo(x), "test_stereo", 2)
        on = np.flatnonzero(np.abs(y[:, 0]) > .05)[0]
        tail = np.abs(y[on + 15500: on + 23000]).max(); assert tail > .002, f"{f['type']}: no tail ({tail:.5f})"
    near(st([fx("deesser", threshold=-24, ratio=3, freq=6000)], stereo(tone(500, 1)), 500), 0, 1, "de-esser leaves lows")
    b = st([fx("bass", amount=4, freq=100, drive=8)], stereo(tone(60, 2)), 120); assert b.min() > -45, f"no harmonics: {b}"


def test_effect_missing_plugin_and_bad_config():
    set_default("test_stereo")
    apply({"chain": [fx("nonsense"), fx("convolver", file="/does/not/exist.wav"), fx("preamp", gain=-6)]}, sink="test_stereo")
    near(level(through(stereo(tone(1000, 1)), "test_stereo", 2), 1000), -6, .3, "the usable effect still runs")
    assert status()["skipped"] == ["convolver"], status()
    bad = os.environ["PAWDIO_SANDBOX"] + "/bad.wav"; open(bad, "w").write("not audio")
    apply({"chain": [fx("convolver", file=bad)]}, sink="test_stereo")
    assert status()["skipped"] == ["convolver"], status()
    assert level(through(stereo(tone(1000, 1)), "test_stereo", 2), 1000).min() > -1, "a broken impulse file silenced the output"


def test_route_stuck_chain_is_dropped():
    """A plugin that is present but broken must not swallow the sound."""
    stop_engine()
    d = os.environ["PAWDIO_SANDBOX"] + "/ladspa"; os.makedirs(d); open(d + "/pawdio_rnnoise.so", "w").write("not a plugin")
    start_engine(LADSPA_PATH=d)
    set_default("test_stereo"); apply({"chain": [fx("denoise", mix=100)]}, sink="test_stereo")
    p = play(stereo(tone(1000, 12)), name="stuck")
    wait_for(lambda: status()["error"] and route_name("stuck") == "test_stereo", 8, what="direct playback without the broken effect")
    p.kill(); stop_engine(); start_engine()


# ------------------------------------------------------------ routing and recovery

def route_name(name):
    return next(iter(links_of(name)), None)


def test_route_bypass_and_modes():
    apply({"chain": [fx("preamp", gain=-10)], "upmix": upmix("rear", front=-90, rear=0)}, apps={"direct-app": "direct", "plain-app": "noupmix"})
    x = stereo(tone(1000, 30))
    ps = [play(x, name=n) for n in ("normal-app", "direct-app", "plain-app")]
    wait_for(lambda: (route_name("normal-app") or "").startswith("pawdio.stereo"), what="upmixed stream")
    wait_for(lambda: route_name("direct-app") == "test_surround51", what="direct stream")
    wait_for(lambda: (route_name("plain-app") or "").startswith("pawdio.main"), what="stream without upmix")
    bus("SetBypass", "true")
    wait_for(lambda: route_name("normal-app") == "test_surround51", what="bypass")
    bus("SetBypass", "false")
    wait_for(lambda: (route_name("normal-app") or "").startswith("pawdio.stereo"), what="bypass off")
    [p.kill() for p in ps]


def test_route_respects_user_choice():
    apply({"chain": [fx("preamp", gain=-10)]})
    p = play(stereo(tone(1000, 30)), name="moved-app")
    wait_for(lambda: (route_name("moved-app") or "").startswith("pawdio.main"), what="processing")
    idx = next(s["index"] for s in json.loads(sh("pactl", "-f", "json", "list", "sink-inputs")) if s["properties"].get("node.name") == "moved-app")
    sh("pactl", "move-sink-input", str(idx), "test_stereo")
    wait_for(lambda: route_name("moved-app") == "test_stereo", what="manual move"); time.sleep(.5)
    assert route_name("moved-app") == "test_stereo", "the engine took the stream back"
    p.kill()


def test_route_default_change():
    apply({"chain": [fx("preamp", gain=-10)]})
    p = play(stereo(tone(1000, 30)), name="follower")
    wait_for(lambda: (route_name("follower") or "").startswith("pawdio.main"), what="processing")
    set_default("test_stereo")
    wait_for(lambda: route_name("follower") == "test_stereo", what="new default without processing")
    set_default("test_surround51")
    wait_for(lambda: (route_name("follower") or "").startswith("pawdio.main"), what="processing again")
    p.kill()


def test_route_survives_crash_and_clean_exit():
    global engine
    apply({"chain": [fx("preamp", gain=-10)]})
    p = play(stereo(tone(1000, 40)), name="survivor")
    wait_for(lambda: (route_name("survivor") or "").startswith("pawdio.main"), what="processing")
    engine.kill(); engine.wait(); engine = None
    wait_for(lambda: route_name("survivor") == "test_surround51", what="direct playback after a crash")
    assert sh("pactl", "get-default-sink").strip() == "test_surround51"
    start_engine()  # reloads its saved settings
    wait_for(lambda: (route_name("survivor") or "").startswith("pawdio.main"), what="processing after restart")
    stop_engine()
    wait_for(lambda: route_name("survivor") == "test_surround51", what="direct playback after quitting")
    p.kill(); start_engine()


def test_route_server_restart():
    apply({"chain": [fx("preamp", gain=-10)]})
    sh(os.environ["PAWDIO_SANDBOX"] + "/server", "restart")
    wait_for(lambda: status().get("connected") and status().get("active"), 12, "engine after a server restart"); time.sleep(.6)
    near(level(through(stereo(tone(1000, 1)), "test_surround51", 6), 1000)[:2], -10, .3, "processing after a server restart")


def test_route_hotplug():
    mod = sh("pactl", "load-module", "module-null-sink", "sink_name=usb_dac", "channels=2").strip()
    set_default("usb_dac"); apply({"chain": [fx("preamp", gain=-5)]}, sink="usb_dac")
    near(level(through(stereo(tone(1000, 1)), "usb_dac", 2), 1000), -5, .3, "hotplugged device")
    p = play(stereo(tone(1000, 20)), name="plugged"); wait_for(lambda: (route_name("plugged") or "").startswith("pawdio"), what="processing")
    sh("pactl", "unload-module", mod)
    wait_for(lambda: route_name("plugged") in ("test_surround51", "test_stereo", "test_surround71"), what="fallback when unplugged")
    wait_for(lambda: not status()["active"], what="chain removal"); p.kill()


def test_route_combine():
    apply(None, combine={"enabled": True, "devices": ["test_stereo", "test_surround51"]})
    wait_for(lambda: any(n["info"]["props"].get("node.name") == "pawdio_everywhere" for n in nodes()), what="combined output")
    time.sleep(.5)
    for s, n in (("test_stereo", 2), ("test_surround51", 6)):
        near(level(through(stereo(tone(1000, 1.2)), s, n, target="pawdio_everywhere"), 1000)[:2], 0, .5, s)


def speak(x):
    """Feed the virtual microphone and record what a recording application hears."""
    r = Recorder("test_mic", 1)
    p = play(np.concatenate([np.zeros(24000), x])[:, None], name="mic-feed", layout="MONO")
    wait_for(lambda: "mic-feed:output_FL" in sh("pw-link", "-o"), what="feed ports")
    sh("pw-link", "mic-feed:output_FL", "test_mic:input_MONO")
    p.wait(); time.sleep(.2)
    return r.stop()


def added_latency():
    """Record the application's own output and the device's in one capture, and compare."""
    click = np.zeros(RATE * 3, np.float32); click[RATE * 2: RATE * 2 + 200] = tone(1000, 200 / RATE, .5) + .3
    path = os.environ["PAWDIO_SANDBOX"] + "/lat.wav"
    p = play(stereo(click), name="clicker"); wait_for(lambda: route_name("clicker"), what="player"); time.sleep(.5)
    rec = subprocess.Popen(["pw-cat", "-r", "--target", "0", "--channels", "2", "--rate", str(RATE), "--format", "f32", "-P", '{"node.name": "lat-rec"}', path], stderr=subprocess.DEVNULL)
    wait_for(lambda: "lat-rec:input_FR" in sh("pw-link", "-i"), what="capture ports")
    sh("pw-link", "clicker:output_FL", "lat-rec:input_FL"); sh("pw-link", "test_surround51:monitor_FL", "lat-rec:input_FR")
    p.wait(); time.sleep(.2); rec.send_signal(2); rec.wait()
    raw = open(path, "rb").read(); x = np.frombuffer(raw[raw.index(b"data") + 8:][: (len(raw) - raw.index(b"data") - 8) // 8 * 8], "<f4").reshape(-1, 2)
    n = 1 << 18; a, b = np.fft.rfft(x[:, 0], n), np.fft.rfft(x[:, 1], n)
    assert np.abs(x).max(axis=0).min() > .05, "a side of the capture is silent"
    return np.fft.irfft(b * np.conj(a), n).argmax() / RATE * 1000


def test_latency():
    apply(None); direct = added_latency()
    apply({"chain": [fx("eq", preamp=0, bands=[{"type": "peak", "freq": 100, "gain": 3, "q": 1, "ch": "all"}])], "protect": False}); eq = added_latency() - direct
    apply({"chain": [], "upmix": upmix("cinema", rear=-4, separation=.9)}); full = added_latency() - direct
    print(f"     added latency: equalizer {eq:.2f} ms; surround with protection {full:.2f} ms, reported {status()['latencyMs']} ms")
    assert abs(eq) < .1, f"the equalizer chain added {eq:.2f} ms"
    assert abs(full - status()["latencyMs"]) < 1.5, f"measured {full:.2f}, reported {status()['latencyMs']}"


def test_mic_chain():
    bus("Apply", json.dumps({"outputs": {}, "inputs": {"test_mic": {"chain": [fx("preamp", gain=-9), fx("denoise", mix=0)]}}}))
    wait_for(lambda: status()["micActive"], what="microphone chain"); time.sleep(.5)
    assert not status()["skipped"], status()
    processed = speak(tone(1000, 2))
    bus("Apply", "{}"); wait_for(lambda: not status()["micActive"], what="chain removal"); time.sleep(.5)
    near(level(processed, 1000) - level(speak(tone(1000, 2)), 1000), -9, .5, "microphone through the chain")


def test_mic_denoise():
    bus("Apply", json.dumps({"outputs": {}, "inputs": {"test_mic": {"chain": [fx("denoise", mix=100)]}}}))
    wait_for(lambda: status()["micActive"], what="microphone chain"); time.sleep(.5)
    noise = np.random.default_rng(1).normal(0, .03, RATE * 4).astype(np.float32)
    rms = lambda y: np.sqrt((y[RATE * 2: RATE * 7 // 2] ** 2).mean())
    cleaned = rms(speak(noise))
    bus("Apply", "{}"); wait_for(lambda: not status()["micActive"], what="chain removal"); time.sleep(.5)
    raw = rms(speak(noise)); assert raw > 1e-3, "the feed itself was silent"
    a = 20 * np.log10(cleaned / raw + 1e-9)
    assert a < -12, f"steady noise only reduced by {a:.1f} dB"


def main():
    filters = sys.argv[1:]
    tests = [(n, f) for n, f in globals().items() if n.startswith("test_") and (not filters or any(x in n for x in filters))]
    assert tests, "no tests match"
    start_engine(); failed = 0
    for name, f in tests:
        t = time.time()
        try:
            set_default("test_surround51") if status().get("defaultSink") != "test_surround51" else None
            f(); print(f"PASS {name} ({time.time() - t:.1f}s)", flush=True)
        except Exception as e:
            failed += 1; print(f"FAIL {name}: {type(e).__name__}: {e}", flush=True)
            if engine is None or engine.poll() is not None:
                print("     engine died:", open(os.environ["PAWDIO_SANDBOX"] + "/engine.log").read()[-600:]); start_engine()
        subprocess.run(["pkill", "-P", str(os.getpid()), "pw-cat"])
        bus("SetBypass", "false"); apply(None)
    stop_engine()
    print(f"{len(tests) - failed}/{len(tests)} passed"); sys.exit(bool(failed))


if __name__ == "__main__":
    main()
