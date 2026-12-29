.pragma library
// Which face Pip makes. Problems first, then what the person is doing, then the music.
function pick(s) {
    if (s.clip) return "worried"
    if (s.notice.indexOf("disconnected") >= 0 || !s.device) return "tilt"
    if (s.mic) return "headset"
    if (s.muted) return "muted"
    if (!s.playing) return "sleepy"
    if (s.surround) return "excited"
    return s.level > 0.72 ? "bliss" : "listening"
}
