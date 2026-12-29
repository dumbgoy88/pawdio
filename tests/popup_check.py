import os, re, subprocess, time, json
scale = float(os.environ["SCALE"]); outs = int(os.environ["OUTPUTS"])
log = open(os.environ["PAWDIO_SANDBOX"] + "/app.log", "w")
app = subprocess.Popen(["build/pawdio"], stderr=log)
def sh(*a): return subprocess.run(a, capture_output=True, text=True).stdout
def status():
    try: return json.loads(sh("build/pawdioctl", "status"))
    except ValueError: return {}
def until(f, what, t=8):
    end = time.time() + t
    while time.time() < end:
        v = f()
        if v: return v
        time.sleep(.05)
    raise SystemExit(f"FAIL {what}\n" + open(log.name).read()[-800:] + open(os.environ["PAWDIO_SANDBOX"] + "/kwin.log").read()[-800:])
until(lambda: status().get("output"), "application")
sni, sni_path = until(lambda: os.path.exists(os.environ["PAWDIO_SANDBOX"] + "/sni") and open(os.environ["PAWDIO_SANDBOX"] + "/sni").read().split(), "tray item")
def activate(x, y):
    # Plasma sends physical pixels counted from the screen's logical corner.
    ox = W if x > W else 0; x, y = ox + (x - ox) * scale, y * scale
    sh("gdbus", "call", "--session", "-d", sni, "-o", sni_path, "-m", "org.kde.StatusNotifierItem.Activate", str(int(x)), str(int(y)))
def kwin(script):
    """Ask KWin itself: runs a script that sends its answer over D-Bus."""
    path = os.environ["PAWDIO_SANDBOX"] + "/q.js"
    open(path, "w").write(script)
    mon = subprocess.Popen(["dbus-monitor", "--session", "interface='org.pawdio.Probe'"], stdout=subprocess.PIPE, text=True); time.sleep(.25)
    n = re.search(r"\d+", sh("gdbus", "call", "--session", "-d", "org.kde.KWin", "-o", "/Scripting", "-m", "org.kde.kwin.Scripting.loadScript", path, f"q{time.time()}"))[0]
    sh("gdbus", "call", "--session", "-d", "org.kde.KWin", "-o", f"/Scripting/Script{n}", "-m", "org.kde.kwin.Script.run"); time.sleep(.3)
    mon.terminate(); m = re.search(r'string "(.*,.*)"', mon.stdout.read())
    return m and m[1].split(",")
def geometry():
    a = kwin('for (const w of workspace.windowList()) if (w.resourceClass.toString().includes("pawdio")) callDBus("org.pawdio.Probe", "/", "org.pawdio.Probe", "at", w.frameGeometry.x + "," + w.frameGeometry.y + "," + w.frameGeometry.width + "," + w.frameGeometry.height + "," + w.active);')
    return a and (*map(float, a[:4]), a[4])
screen = kwin('const g = workspace.screens[0].geometry; callDBus("org.pawdio.Probe", "/", "org.pawdio.Probe", "at", g.width + "," + g.height + "," + workspace.screens[0].devicePixelRatio);')
W, H = float(screen[0]), float(screen[1]); bad = float(screen[2]) != scale
print(f"{'FAIL' if bad else 'PASS'} screen: {W:.0f}x{H:.0f} logical, scale {screen[2]}")
spots = {"bottom": (W * .8, H - 10), "top": (W * .8, 10), "left": (10, H * .5), "right": (W - 10, H * .5), "corner": (W - 12, H - 8)}
if outs > 1: spots = {"second screen": (W * 1.7, H - 10), **spots}  # first: a fresh window must open there too
for name, (x, y) in spots.items():
    activate(x, y); until(lambda: status().get("popup"), f"popup at {name}"); time.sleep(.3); g = geometry()
    if not g: print("FAIL", name, "KWin does not list the window"); bad += 1; continue
    gx, gy, gw, gh, active = g; ox = W if x > W else 0
    inside = gx >= ox - 1 and gy >= -1 and gx + gw <= ox + W + 1 and gy + gh <= H + 1
    near = {"bottom": H - gy - gh, "corner": H - gy - gh, "second screen": H - gy - gh, "top": gy, "left": gx, "right": W - gx - gw}[name]
    ok = inside and 0 <= near <= 12 and (name not in ("bottom", "top") or abs(gx + gw / 2 - x) < 3)
    print("PASS" if ok else "FAIL", f"{name}: {gw:.0f}x{gh:.0f} at {gx:.0f},{gy:.0f}, {near:.0f} from the edge, active={active}"); bad += not ok
    time.sleep(.3); activate(x, y); until(lambda: not status().get("popup"), "second click closes"); time.sleep(.35)
sh("build/pawdioctl", "quit"); rc = app.wait(5); print("PASS" if rc == 0 else "FAIL", "exit code", rc); raise SystemExit(bool(bad or rc))
