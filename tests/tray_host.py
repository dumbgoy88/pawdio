"""A stand-in for Plasma's tray, so StatusNotifierItems export themselves."""
import os
import dbus, dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib
DBusGMainLoop(set_as_default=True)
I = "org.kde.StatusNotifierWatcher"
class Watcher(dbus.service.Object):
    @dbus.service.method(I, in_signature="s", sender_keyword="who")
    def RegisterStatusNotifierItem(self, s, who=None):
        # Either a bus name, or an object path on the caller's connection.
        open(os.environ["PAWDIO_SANDBOX"] + "/sni", "w").write(f"{who} {s}" if s.startswith("/") else f"{s} /StatusNotifierItem")
    @dbus.service.method(I, in_signature="s")
    def RegisterStatusNotifierHost(self, s): pass
    @dbus.service.method(dbus.PROPERTIES_IFACE, in_signature="ss", out_signature="v")
    def Get(self, i, p): return {"IsStatusNotifierHostRegistered": True, "ProtocolVersion": 0}.get(p, dbus.Array([], signature="s"))
    @dbus.service.method(dbus.PROPERTIES_IFACE, in_signature="s", out_signature="a{sv}")
    def GetAll(self, i): return {"IsStatusNotifierHostRegistered": True, "ProtocolVersion": 0}
bus = dbus.SessionBus(); name = dbus.service.BusName(I, bus); w = Watcher(bus, "/StatusNotifierWatcher"); GLib.MainLoop().run()
