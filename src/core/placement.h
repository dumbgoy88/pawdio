// Where the mixer opens, given where the tray icon is.
#pragma once
#include <QList>
#include <QRect>
#include <QSize>
#include <climits>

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

struct ScreenInfo {
    QRect geometry; // logical
    double dpr = 1;
};
struct IconSpot {
    int screen = -1; // -1: the point is on no screen
    QPoint pos;      // logical, global
};

// Plasma reports a click on the tray in the screen's physical pixels, counted from the
// screen's logical corner: 3978,1055 on a 200% screen starting at 2560,0 arrives as 5396,2110.
// Other trays send logical coordinates. Tray icons sit in panels, so of all readings that
// land on a screen the one closest to an edge is right.
inline IconSpot locateIcon(const QList<ScreenInfo> &screens, const QPoint &p)
{
    IconSpot best;
    int bestDistance = INT_MAX;
    for (int i = 0; i < screens.size(); ++i) {
        const QRect g = screens[i].geometry;
        for (double dpr : {screens[i].dpr, 1.0}) {
            const QPoint q = g.topLeft() + (QPointF(p - g.topLeft()) / dpr).toPoint();
            if (!g.contains(q))
                continue;
            const int d = std::min({q.x() - g.left(), g.right() - q.x(), q.y() - g.top(), g.bottom() - q.y()});
            if (d < bestDistance) {
                bestDistance = d;
                best = {i, q};
            }
        }
    }
    return best;
}
