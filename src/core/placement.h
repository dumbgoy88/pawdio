// Where the mixer opens, given where the tray icon is.
#pragma once
#include <QRect>
#include <QSize>

struct Placement {
    Qt::Edge edge = Qt::BottomEdge; // the screen edge the panel is on
    QPoint pos;                     // top-left corner, relative to the screen
};

// `reserved` is the space panels take from each edge when it is known (X11); under Wayland
// the compositor keeps layer surfaces clear of panels by itself.
inline Placement placePopup(const QRect &screen, const QPoint &icon, const QSize &size, int gap = 6, const QMargins &reserved = {})
{
    const QPoint p = icon - screen.topLeft();
    const int l = p.x(), r = screen.width() - p.x(), t = p.y(), b = screen.height() - p.y();
    Placement out;
    const int nearest = std::min({l, r, t, b});
    // In a corner, prefer the horizontal panels most desktops use.
    out.edge = nearest == b || b <= nearest + 8 ? Qt::BottomEdge : nearest == t || t <= nearest + 8 ? Qt::TopEdge : nearest == l ? Qt::LeftEdge : Qt::RightEdge;
    const auto fit = [&](int center, int length, int room) { return std::clamp(center - length / 2, gap, std::max(gap, room - length - gap)); };
    switch (out.edge) {
    case Qt::TopEdge: out.pos = {fit(p.x(), size.width(), screen.width()), reserved.top() + gap}; break;
    case Qt::BottomEdge: out.pos = {fit(p.x(), size.width(), screen.width()), std::max(0, screen.height() - reserved.bottom() - size.height() - gap)}; break;
    case Qt::LeftEdge: out.pos = {reserved.left() + gap, fit(p.y(), size.height(), screen.height())}; break;
    case Qt::RightEdge: out.pos = {std::max(0, screen.width() - reserved.right() - size.width() - gap), fit(p.y(), size.height(), screen.height())}; break;
    }
    return out;
}
