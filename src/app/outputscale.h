// Resolution of each Wayland output by name, to work out its true scale. Qt rounds a screen's
// fractional scale up, but Plasma multiplies tray positions by the real one.
#pragma once
#include <QHash>
#include <QSize>
#include <QString>
QHash<QString, QSize> waylandOutputPixels(); // current mode, rotated like the screen; empty elsewhere
