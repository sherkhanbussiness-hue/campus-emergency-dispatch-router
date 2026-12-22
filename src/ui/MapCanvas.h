#pragma once
#include "Camera.h"
#include "sim/Simulation.h"

namespace ui {
struct Trace;

class MapCanvas {
public:
    enum class Tool { Incident, Inspect, Start, Goal, Traffic };
    Tool tool = Tool::Incident;
    int severity = 2;
    float serviceS = 30.0f, traffic = 2.0f;
    bool fit = true, showSearch = true;
    core::NodeId node = core::kNoNode;
    core::EdgeId edge = core::kNoEdge;
    core::NodeId focus = core::kNoNode;

    void draw(sim::Simulation& sim, Trace& trace, const std::string& name);
private:
    Camera camera_;
    bool dragging_ = false, autoFit_ = true;
    int button_ = -1;
    core::Vec2 startMouse_{}, startOrigin_{}, lastSize_{};
    void frame(const core::Graph& g, core::Vec2 size);
};
}
