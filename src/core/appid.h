// Stable identity for the application behind an audio stream.
#pragma once
#include <QString>
#include <QVariantMap>

struct AppIdentity {
    QString key;   // persistent, e.g. "firefox", "steam:1091500", "wine:game.exe"
    QString name;  // friendly
    QString icon;  // icon theme name, may be empty
    bool event = false; // short notification sound
};
// Accepts PulseAudio stream properties merged over client properties, or PipeWire node
// properties: both use the same names. Never uses PIDs or node IDs.
AppIdentity identifyApp(const QVariantMap &props);
