// src/core/Pathfinding.cpp
#include "Pathfinding.h"
#include "MinHeap.h"
#include <algorithm>
#include <chrono>
#include <cmath>

namespace core {

double estimate(const Graph& g, NodeId a, NodeId b, Heuristic h) {
    if (h == Heuristic::Zero || g.maxSpeedMps() <= 0.0) return 0.0;
    const double dx = std::abs(g.node(a).pos.x - g.node(b).pos.x);
    const double dy = std::abs(g.node(a).pos.y - g.node(b).pos.y);
    const double d = (h == Heuristic::Euclidean) ? std::hypot(dx, dy) : dx + dy;
    return d / g.maxSpeedMps();   // fastest possible speed: optimistic time
}

SearchResult findPath(const Graph& g, NodeId src, NodeId dst,
                      Heuristic h, bool recordTrace) {
    SearchResult r;
    const std::size_t n = g.nodeCount();
    if (src >= n || dst >= n) return r;
    const auto start = std::chrono::steady_clock::now();

    std::vector<double> cost(n, kInf);
    std::vector<EdgeId> via(n, kNoEdge);
    std::vector<char> closed(n, 0);
    IndexedMinHeap open(n);

    auto record = [&](TraceEvent::Type t, NodeId v) {
        if (recordTrace)
            r.trace.push_back({t, v, static_cast<std::uint32_t>(open.size())});
    };

    cost[src] = 0.0;
    const double h0 = estimate(g, src, dst, h);
    open.pushOrDecrease(src, h0, h0);
    record(TraceEvent::Type::Discover, src);

    while (!open.empty()) {
        r.peakHeap = std::max(r.peakHeap, open.size());
        const NodeId u = open.popMin().id;
        closed[u] = 1;
        ++r.nodesExpanded;
        record(TraceEvent::Type::Expand, u);
        if (u == dst) { r.found = true; break; }

        for (EdgeId eid : g.outEdges(u)) {
            const double w = g.travelTime(eid);
            const NodeId v = g.edge(eid).to;
            if (w == kInf || closed[v]) continue;   // closed nodes stay closed
            const double next = cost[u] + w;
            if (next >= cost[v]) continue;
            cost[v] = next;
            via[v] = eid;
            ++r.edgesRelaxed;
            const double hv = estimate(g, v, dst, h);
            const bool isNew = !open.contains(v);
            open.pushOrDecrease(v, next + hv, hv);
            if (isNew) record(TraceEvent::Type::Discover, v);
        }
    }

    if (r.found) {
        r.costS = cost[dst];
        for (NodeId v = dst; v != src; v = g.edge(via[v]).from) {
            r.nodes.push_back(v);
            r.edges.push_back(via[v]);
            r.lengthM += g.edge(via[v]).lengthM;
        }
        r.nodes.push_back(src);
        std::reverse(r.nodes.begin(), r.nodes.end());
        std::reverse(r.edges.begin(), r.edges.end());
    }
    r.elapsedMs = std::chrono::duration<double, std::milli>(
                      std::chrono::steady_clock::now() - start).count();
    return r;
}
}
