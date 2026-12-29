#!/usr/bin/env python3
"""Drives the real application in the sandbox through pawdioctl and checks the server's state."""
import sys
from lab import *

CFG = os.environ["XDG_CONFIG_HOME"] + "/pawdio/"
app = None


def ctl(*a, ok=True):
    r = subprocess.run(["build/pawdioctl", *a], capture_output=True, text=True)
    assert not ok or r.returncode == 0, f"pawdioctl {a}: {r.stderr}"
    return r


def state():
    return json.loads(ctl("status").stdout)


def start(cfg=None):
    global app
    if cfg is not None:
        os.makedirs(CFG, exist_ok=True); json.dump(cfg, open(CFG + "config.json", "w"))
    env = {**os.environ, "LADSPA_PATH": os.path.abspath("build") + ":/usr/lib/ladspa"}
    app = subprocess.Popen(["build/pawdio"], env=env, stderr=open(os.environ["PAWDIO_SANDBOX"] + "/app.log", "a"))
    wait_for(lambda: subprocess.run(["build/pawdioctl", "status"], capture_output=True).returncode == 0 and state()["output"], what="application")


def stop():
    global app
    if app:
        ctl("quit", ok=False); rc = app.wait(5); app = None
        assert rc == 0, f"the application exited with {rc}"


def sinks(): return {s["name"]: s for s in json.loads(sh("pactl", "-f", "json", "list", "sinks"))}
def percent(o): return round(max(v["value"] for v in o["volume"].values()) / 655.36)
def inputs(): return {s["properties"].get("node.name"): s for s in json.loads(sh("pactl", "-f", "json", "list", "sink-inputs"))}
def quiet(secs=40): return np.stack([tone(1000, secs)] * 2, 1)
def props(name, binary): return {"application.name": name, "application.process.binary": binary, "node.name": name}
def config(): return json.load(open(CFG + "config.json"))
def app_entry(key): return next((a for a in state()["applications"] if a["key"] == key), None)
def target(name): return next(iter(links_of(name)), "") or ""


def test_master_volume():
    v0 = percent(sinks()["test_surround51"]); start()
    assert percent(sinks()["test_surround51"]) == v0, "starting changed the volume"
    ctl("volume", "40"); wait_for(lambda: percent(sinks()["test_surround51"]) == 40, what="volume 40")
    assert len({v["value"] for v in sinks()["test_surround51"]["volume"].values()}) == 1, "channels lost their volume"
    ctl("volume", "+5"); wait_for(lambda: percent(sinks()["test_surround51"]) == 45, what="volume 45")
    ctl("volume", "500"); wait_for(lambda: percent(sinks()["test_surround51"]) == 100, what="cap at 100")
    ctl("mute"); wait_for(lambda: sinks()["test_surround51"]["mute"], what="mute")
    ctl("volume", "+1"); wait_for(lambda: not sinks()["test_surround51"]["mute"], what="raising unmutes")
    assert ctl("volume", "loud", ok=False).returncode and ctl("nonsense", ok=False).returncode


def test_app_volume_memory():
    start(); p = play(quiet(), name="player", extra=props("Player", "player"))
    wait_for(lambda: app_entry("player"), what="stream in the mixer")
    ctl("app", "player", "30"); wait_for(lambda: percent(inputs()["Player"]) == 30, what="application volume")
    p.kill(); wait_for(lambda: app_entry("player")["streams"] == 0, what="stream gone")
    time.sleep(.6); stop(); start()
    p = play(quiet(), name="player", extra=props("Player", "player"))
    wait_for(lambda: "Player" in inputs() and percent(inputs()["Player"]) == 30, what="restored volume")
    time.sleep(1.7); sh("pactl", "set-sink-input-volume", str(inputs()["Player"]["index"]), "60%")
    wait_for(lambda: app_entry("player")["volume"] == 60, what="outside change shown"); p.kill()
    time.sleep(.8); assert config()["apps"]["player"]["volume"] == .6, "outside change not remembered"


def test_app_grouping():
    start(); ps = [play(quiet(), name=f"g{i}", extra=props("Browser", "browser") | {"node.name": f"g{i}"}) for i in range(3)]
    wait_for(lambda: (app_entry("browser") or {}).get("streams") == 3, what="three grouped streams")
    sh("pactl", "set-sink-input-volume", str(inputs()["g0"]["index"]), "50%")
    time.sleep(.3); ctl("app", "browser", "40")
    wait_for(lambda: [percent(inputs()[f"g{i}"]) for i in range(3)] == [20, 40, 40], what="proportional group volume")
    for i in range(12):  # short-lived sounds must neither pile up nor crash anything
        play(quiet(.05), name=f"blip{i}", extra=props("Blip", "blip") | {"media.role": "event"}).wait()
    keys = [a["key"] for a in state()["applications"]]
    assert keys.count("events") <= 1 and "blip" not in keys, keys
    [p.kill() for p in ps]


def test_profiles_and_undo():
    start(); p = play(quiet(), name="music", extra=props("Music", "music"))
    ctl("profile", "Movies"); wait_for(lambda: target("Music").startswith("pawdio.stereo"), 8, "surround chain")
    s = state(); assert (s["profile"], s["surround"]) == ("Movies", "cinema"), s
    ctl("surround", "rear"); wait_for(lambda: state()["surround"] == "rear", what="mode")
    ctl("undo"); wait_for(lambda: state()["surround"] == "cinema", what="undo")
    ctl("bypass", "on"); wait_for(lambda: target("Music") == "test_surround51", what="bypass")
    ctl("bypass", "off"); wait_for(lambda: target("Music").startswith("pawdio."), what="bypass off")
    ctl("output", "Test Stereo"); wait_for(lambda: target("Music") == "test_stereo", what="other output")
    assert state()["profile"] == "Unprocessed", "each output keeps its own profile"
    ctl("output", "Test Surround 5.1"); wait_for(lambda: target("Music").startswith("pawdio."), what="profile of the first output")
    stop(); time.sleep(.5)
    assert target("Music").startswith("pawdio."), "closing the interface stopped the processing"
    p.kill()


def test_rules():
    rule = lambda i, w, v, p: {"id": i, "when": w, "value": v, "profile": p, "enabled": True}
    start({"rules": [rule("a", "playing", "game", "gaming"), rule("b", "playing", "film", "movies")]})
    ctl("profile", "music"); film = play(quiet(), name="film", extra=props("Film", "film"))
    wait_for(lambda: state()["profile"] == "Movies", what="film rule")
    game = play(quiet(), name="game", extra=props("Game", "game"))
    wait_for(lambda: state()["profile"] == "Gaming", what="higher-priority rule")
    ctl("profile", "headphones"); time.sleep(1); assert state()["profile"] == "Headphones", "a rule overrode a manual choice"
    game.kill(); wait_for(lambda: state()["profile"] == "Movies", what="next rule newly on top")
    ctl("profile", "music"); film.kill(); time.sleep(1); assert state()["profile"] == "Music", "manual choice lost when the rule ended"


def test_automatic_profiles_never_raise_volume():
    prof = {"id": "loud", "name": "Loud", "parts": {"volume": True}, "data": {"volume": 1.0, "chain": []}}
    start({"profiles": [prof], "rules": [{"id": "a", "when": "playing", "value": "film", "profile": "loud", "enabled": True}]})
    ctl("volume", "20"); film = play(quiet(), name="film", extra=props("Film", "film"))
    wait_for(lambda: state()["profile"] == "Loud", what="rule"); time.sleep(.4)
    assert percent(sinks()["test_surround51"]) == 20, "an automatic profile raised the volume"
    ctl("profile", "music"); ctl("profile", "loud"); wait_for(lambda: percent(sinks()["test_surround51"]) == 100, what="chosen by hand"); film.kill()


def test_output_rule_and_hotplug():
    start({"apps": {"player": {"output": "usb_dac"}}}); p = play(quiet(), name="player", extra=props("Player", "player"))
    wait_for(lambda: target("Player") == "test_surround51", what="default while the device is missing")
    m = sh("pactl", "load-module", "module-null-sink", "sink_name=usb_dac").strip()
    wait_for(lambda: target("Player") == "usb_dac", what="preferred device after plugging in")
    sh("pactl", "unload-module", m); wait_for(lambda: target("Player").startswith("test_"), what="fallback"); p.kill()


def test_volume_limit():
    start({"devices": {"test_surround51": {"limit": .5}}}); ctl("volume", "90")
    wait_for(lambda: percent(sinks()["test_surround51"]) == 50, what="limit")
    sh("pactl", "set-sink-volume", "test_surround51", "80%"); wait_for(lambda: percent(sinks()["test_surround51"]) == 50, what="limit against others")


def test_mixer_leaves_no_streams_behind():
    start(); count = lambda: len(sh("pactl", "list", "short", "source-outputs").splitlines())
    for playing in (False, True):
        p = play(quiet(), name="music", extra=props("Music", "music")) if playing else None
        time.sleep(.5)
        for _ in range(4):
            ctl("mixer"); time.sleep(.25); ctl("mixer"); time.sleep(.35)
        ctl("mixer"); time.sleep(.8); assert bool(count()) == playing, f"{count()} meters while the mixer is open"
        ctl("mixer"); wait_for(lambda: count() == 0, 3, f"no meters after closing (playing={playing}, left {count()})")
        if p: p.kill()


def test_server_restart():
    start(); ctl("profile", "music"); wait_for(lambda: state()["processing"], 8, "processing")
    sh(os.environ["PAWDIO_SANDBOX"] + "/server", "restart")
    wait_for(lambda: state()["output"] and state()["processing"], 20, "recovery after a server restart")
    p = play(quiet(), name="again", extra=props("Again", "again"))
    wait_for(lambda: app_entry("again") and target("Again").startswith("pawdio."), 8, "new streams after the restart"); p.kill()


def test_damaged_settings():
    os.makedirs(CFG, exist_ok=True); open(CFG + "config.json", "w").write('{"processing": [broken'); open(CFG + "engine.json", "w").write("\0\1")
    start(); assert state()["volume"] >= 0 and any(".damaged-" in f for f in os.listdir(CFG))


def test_recover():
    start(); ctl("profile", "movies"); p = play(quiet(), name="music", extra=props("Music", "music"))
    wait_for(lambda: target("Music").startswith("pawdio."), 8, "processing"); time.sleep(.6)
    r = ctl("recover"); assert "directly on: test_surround51" in r.stdout, r.stdout
    global app; assert app.wait(5) == 0; app = None
    wait_for(lambda: target("Music") == "test_surround51", what="plain audio")
    start(); time.sleep(1); assert target("Music") == "test_surround51" and not state()["processing"], "processing came back"
    assert any("before-recovery" in f for f in os.listdir(CFG)); p.kill()


def test_recover_hung_engine():
    start(); ctl("profile", "movies"); wait_for(lambda: state()["processing"], 8, "processing")
    p = play(quiet(), name="music", extra=props("Music", "music")); pid = bus_pid("org.pawdio.Engine")
    os.kill(pid, 19)  # SIGSTOP: alive, but answers nothing
    ctl("recover"); global app; app.wait(8); app = None
    wait_for(lambda: target("Music") == "test_surround51", what="plain audio after a hang"); p.kill()


def test_diagnostics_are_redacted():
    start(); t = ctl("diagnostics").stdout
    assert "Pawdio: 0." in t and "test_surround51" in t, t
    assert os.environ.get("USER", "\0") not in t and os.uname().nodename not in t, "personal details in the report"


def main():
    names = [n for n in globals() if n.startswith("test_") and (len(sys.argv) < 2 or any(a in n for a in sys.argv[1:]))]
    assert names; failed = 0
    for n in names:
        t = time.time()
        try:
            sh("pactl", "set-default-sink", "test_surround51"); n == "test_master_volume" or sh("pactl", "set-sink-volume", "test_surround51", "70%")
            sh("rm", "-rf", CFG); globals()[n](); stop(); print(f"PASS {n} ({time.time() - t:.1f}s)", flush=True)
        except Exception as e:
            failed += 1; print(f"FAIL {n}: {type(e).__name__}: {e}", flush=True)
            print("     log:", open(os.environ["PAWDIO_SANDBOX"] + "/app.log").read()[-500:])
        subprocess.run(["pkill", "-P", str(os.getpid()), "pw-cat"]); stop()
        subprocess.run(["gdbus", "call", "--session", "-d", "org.pawdio.Engine", "-o", "/Engine", "-m", "org.pawdio.Engine.Quit"], capture_output=True); time.sleep(.3)
    print(f"{len(names) - failed}/{len(names)} passed"); sys.exit(bool(failed))


if __name__ == "__main__":
    main()
