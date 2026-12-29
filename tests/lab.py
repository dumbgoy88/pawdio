"""Helpers for measuring real audio inside tests/sandbox.sh."""
import json, os, subprocess, tempfile, time, wave
import numpy as np

RATE = 48000
LAYOUT = {1: "MONO", 2: "FL,FR", 6: "FL,FR,FC,LFE,RL,RR", 8: "FL,FR,FC,LFE,RL,RR,SL,SR"}
SIDE51 = "FL,FR,FC,LFE,SL,SR"

assert os.environ.get("PAWDIO_SANDBOX"), "refusing to run outside tests/sandbox.sh"


def sh(*cmd, check=True):
    r = subprocess.run(cmd, capture_output=True, text=True)
    assert not check or r.returncode == 0, f"{cmd}: {r.stderr.strip()}"
    return r.stdout


def write_wav(path, data):
    data = np.atleast_2d(np.asarray(data, dtype=np.float32))
    if data.shape[0] < data.shape[1]:
        data = data.T
    with wave.open(path, "wb") as w:
        w.setnchannels(data.shape[1]); w.setsampwidth(4); w.setframerate(RATE)
        w.writeframes((np.clip(data, -1, 1) * 2147483000).astype("<i4").tobytes())
    return path


def play(data, target=None, name="lab-player", layout=None, extra=None):
    """Start pw-cat playing `data` (frames x channels). Returns the process."""
    data = np.atleast_2d(np.asarray(data, dtype=np.float32))
    if data.shape[0] < data.shape[1]:
        data = data.T
    path = tempfile.mktemp(suffix=".wav", dir=os.environ["PAWDIO_SANDBOX"])
    write_wav(path, data)
    props = {"application.name": name, "node.name": name, "state.restore-target": "false"}
    props.update(extra or {})
    cmd = ["pw-cat", "-p", "--channel-map", layout or LAYOUT[data.shape[1]], "-P", json.dumps(props)]
    if target:
        cmd += ["--target", target]
    return subprocess.Popen(cmd + [path], stderr=subprocess.DEVNULL)


class Recorder:
    """Records a sink's monitor (or a source) through the PulseAudio layer."""

    def __init__(self, source, channels):
        self.path = tempfile.mktemp(suffix=".raw", dir=os.environ["PAWDIO_SANDBOX"])
        self.channels = channels
        maps = {1: "mono", 2: "front-left,front-right",
                6: "front-left,front-right,front-center,lfe,rear-left,rear-right",
                8: "front-left,front-right,front-center,lfe,rear-left,rear-right,side-left,side-right"}
        self.f = open(self.path, "wb")
        self.p = subprocess.Popen(["parec", "-d", source, "--format=float32le", f"--rate={RATE}",
                                   f"--channels={channels}", f"--channel-map={maps[channels]}",
                                   "--latency-msec=20", "--client-name=lab-recorder"], stdout=self.f)
        time.sleep(0.25)

    def stop(self):
        self.p.terminate(); self.p.wait(); self.f.close()
        raw = np.fromfile(self.path, dtype="<f4")
        return raw[: len(raw) // self.channels * self.channels].reshape(-1, self.channels)


def through(data, sink, channels, settle=0.0, monitor=None, **kw):
    """Play data and return what arrived at the monitor of `sink`."""
    r = Recorder((monitor or sink) + ".monitor", channels)
    p = play(data, **kw)
    time.sleep(settle)
    p.wait(); time.sleep(0.15)
    return r.stop()


def tone(freq, secs=1.0, amp=0.1):
    t = np.arange(int(RATE * secs)) / RATE
    env = np.minimum(1, np.minimum(t, secs - t) / 0.01)
    return amp * np.sin(2 * np.pi * freq * t) * env


def level(x, freq, amp=0.1):
    """Amplitude of `freq` in the loud middle of x, per channel, relative to amp, in dB."""
    x = np.atleast_2d(x.T).T
    e = np.convolve((x ** 2).sum(axis=1), np.ones(480), "same")
    if e.max() < 1e-12:
        return np.full(x.shape[1], -200.0)
    on = np.flatnonzero(e > e.max() * 0.01)
    a, b = on[0], on[-1]
    n = b - a
    seg = x[a + n // 3: b - n // 5]
    t = np.arange(len(seg)) / RATE
    w = np.hanning(len(seg))[:, None]
    c = (seg * w * np.exp(-2j * np.pi * freq * t)[:, None]).sum(axis=0) * 2 / w.sum()
    return 20 * np.log10(np.abs(c) / amp + 1e-10)


def nodes():
    return [o for o in json.loads(sh("pw-dump")) if o["type"].endswith("Node")]


def links_of(name):
    dump = json.loads(sh("pw-dump"))
    names = {o["id"]: o["info"]["props"].get("node.name") for o in dump if o["type"].endswith("Node")}
    out = set()
    for o in dump:
        if o["type"].endswith("Link") and names.get(o["info"]["output-node-id"]) == name:
            out.add(names.get(o["info"]["input-node-id"]))
    return out


def wait_for(cond, timeout=5.0, what="condition"):
    end = time.time() + timeout
    while time.time() < end:
        v = cond()
        if v:
            return v
        time.sleep(0.05)
    raise AssertionError(f"timed out waiting for {what}")


def bus_pid(name):
    """PID behind a bus name in this sandbox. Never match by process name: other sandboxes may run."""
    out = sh("gdbus", "call", "--session", "-d", "org.freedesktop.DBus", "-o", "/", "-m", "org.freedesktop.DBus.GetConnectionUnixProcessID", name, check=False)
    return int(out.split()[1].rstrip(",)")) if out else None
