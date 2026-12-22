// src/core/Pathfinding.h
#pragma once
#include "Graph.h"
#include <cstdint>
#include <vector>

namespace core {

enum class Heuristic { Zero, Euclidean, Manhattan };   // Zero = Dijkstra

struct TraceEvent {                       // drives the step-by-step animation
    enum class Type { Discover, Expand };
    Type type; NodeId node; std::uint32_t heapSize;
};

struct SearchResult {
    bool found = false;
    std::vector<NodeId> nodes;
    std::vector<EdgeId> edges;
    double costS = kInf;                  // travel time, seconds
    double lengthM = 0.0;
    std::size_t nodesExpanded = 0, edgesRelaxed = 0, peakHeap = 0;
    double elapsedMs = 0.0;
    std::vector<TraceEvent> trace;
};

double estimate(const Graph& g, NodeId a, NodeId b, Heuristic h);  // seconds
SearchResult findPath(const Graph& g, NodeId src, NodeId dst,
                      Heuristic h, bool recordTrace = false);
}
