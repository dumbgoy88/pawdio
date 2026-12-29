#!/usr/bin/env python3
"""CPU, memory and latency of the real programs, in the sandbox. About 50 seconds."""
import sys
from test_app import *
import test_app as T
TICK = os.sysconf("SC_CLK_TCK")
def cpu(pid):
    f = open(f"/proc/{pid}/stat").read().rsplit(")", 1)[1].split(); return (int(f[11]) + int(f[12])) / TICK
def pss(pid):
    return next(int(l.split()[1]) for l in open(f"/proc/{pid}/smaps_rollup") if l.startswith("Pss:")) / 1024
def load(pid, secs): a = cpu(pid); time.sleep(secs); return (cpu(pid) - a) / secs * 100
def eng(): return bus_pid("org.pawdio.Engine")
T.start(); time.sleep(2)
print(f"tray only, nothing playing:      app {load(T.app.pid, 8):.2f}% CPU, {pss(T.app.pid):.0f} MB")
ctl("mixer"); time.sleep(1); p = play(quiet(60), name="m", extra=props("Music", "music"))
time.sleep(1); print(f"mixer open, music, meters:       app {load(T.app.pid, 5):.2f}% CPU, {pss(T.app.pid):.0f} MB (offscreen software rendering)")
ctl("mixer"); time.sleep(1); print(f"mixer closed again, music:       app {load(T.app.pid, 6):.2f}% CPU, {pss(T.app.pid):.0f} MB")
ctl("profile", "Movies"); wait_for(lambda: target("Music").startswith("pawdio."), 8, "chain"); time.sleep(1); e = eng()
print(f"Movies profile, 5.1 output:      engine {load(e, 6):.2f}% CPU, {pss(e):.0f} MB")
ctl("bypass", "on"); time.sleep(2); print(f"bypassed, music still playing:   engine {load(e, 6):.2f}% CPU")
ctl("bypass", "off"); p.kill(); time.sleep(8); print(f"processing on, nothing playing:  engine {load(e, 6):.2f}% CPU")
T.stop()
