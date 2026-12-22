// src/core/Types.h
#pragma once
#include <cstdint>
#include <limits>

namespace core {
using NodeId = std::uint32_t;   // dense index 0..V-1
using EdgeId = std::uint32_t;   // dense index 0..E-1 (directed edges)
inline constexpr NodeId kNoNode = std::numeric_limits<NodeId>::max();
inline constexpr EdgeId kNoEdge = std::numeric_limits<EdgeId>::max();
inline constexpr double kInf    = std::numeric_limits<double>::infinity();
struct Vec2 { double x = 0.0, y = 0.0; };   // metres, +x right, +y down
}
