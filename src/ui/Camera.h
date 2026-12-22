// src/ui/Camera.h
#pragma once
#include "core/Types.h"
#include <algorithm>

namespace ui {
struct Camera {
    core::Vec2 origin;        // world point at the canvas top-left
    double zoom = 1.0;        // pixels per metre

    core::Vec2 toScreen(core::Vec2 w, core::Vec2 c) const {
        return {c.x + (w.x - origin.x) * zoom, c.y + (w.y - origin.y) * zoom};
    }
    core::Vec2 toWorld(core::Vec2 s, core::Vec2 c) const {
        return {origin.x + (s.x - c.x) / zoom, origin.y + (s.y - c.y) / zoom};
    }
    void zoomAt(core::Vec2 mouse, core::Vec2 c, double factor) {
        const core::Vec2 before = toWorld(mouse, c);
        zoom = std::clamp(zoom * factor, 0.3, 5.0);
        const core::Vec2 after = toWorld(mouse, c);
        origin.x += before.x - after.x;
        origin.y += before.y - after.y;
    }
};

inline double distanceToSegment(core::Vec2 p, core::Vec2 a, core::Vec2 b) {
    const double dx = b.x - a.x, dy = b.y - a.y;
    const double len2 = dx * dx + dy * dy;
    const double t = len2 > 0
        ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / len2, 0.0, 1.0) : 0.0;
    const double ex = p.x - (a.x + t * dx), ey = p.y - (a.y + t * dy);
    return ex * ex + ey * ey;   // SQUARED distance; compare with radius squared
}
}
