// src/sim/Model.h
#pragma once
#include "core/Pathfinding.h"
#include <string>
#include <variant>
#include <vector>

namespace sim {
enum class UnitStatus { Idle, EnRoute, OnScene, Holding };

struct Vehicle {
    std::uint32_t id = 0;
    std::string callsign;
    UnitStatus status = UnitStatus::Idle;
    core::NodeId atNode = core::kNoNode;   // valid when not on a road
    core::EdgeId onEdge = core::kNoEdge;
    double progress = 0.0;                 // 0..1 along onEdge
    bool retreating = false;               // driving back to edge.from
    std::vector<core::EdgeId> route;       // roads after onEdge
    std::uint32_t incidentId = 0;          // 0 = none
    double etaS = 0.0, serviceLeftS = 0.0;
};

struct Incident {
    std::uint32_t id = 0;
    core::NodeId node = core::kNoNode;
    int severity = 1;
    double serviceS = 30.0, createdAtS = 0.0;
    bool assigned = false, resolved = false;
};

struct AddIncident { core::NodeId node; int severity; double serviceS; };
struct SetRoad     { core::EdgeId edge; core::EdgeState state; };
struct Undo {};
struct Redo {};
using Command = std::variant<AddIncident, SetRoad, Undo, Redo>;
}
