"""Plausible-looking playback for screenshots."""
from lab import *
rng = np.random.default_rng(3)
def music(secs, amp):
    n = RATE * secs; t = np.arange(n) / RATE
    x = np.cumsum(rng.normal(0, 1, (n, 2)), axis=0); x -= np.convolve(x[:, 0], np.ones(400) / 400, "same")[:, None]
    x *= (0.55 + 0.45 * np.sin(2 * np.pi * 2 * t)[:, None])
    return (x / np.abs(x).max() * amp).astype(np.float32)
P = lambda n, b, i, **k: dict({"application.name": n, "application.process.binary": b, "application.icon-name": i, "node.name": n}, **k)
ps = [play(music(40, .8), name="Firefox", extra=P("Firefox", "firefox", "firefox", **{"media.name": "Lofi stream"})),
      play(music(40, .4), name="fooyin", extra=P("PipeWire ALSA [fooyin]", "fooyin", "org.fooyin.fooyin", **{"media.name": "Koi no Lesson"})),
      play(music(40, .3), name="Discord", extra=P("WEBRTC VoiceEngine", "Discord", "discord", **{"media.name": "playStream"})),
      play(music(40, .5), name="game", extra=P("Hades.exe", "wine64-preloader", "", **{"media.name": "FMOD"}))]
[p.wait() for p in ps]
