#include "core/Pathfinding.h"
#include "sim/MapLoader.h"
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <cmath>
#include <vector>

using namespace core;
namespace {
void verifyPath(const Graph& g, NodeId a, NodeId b, const SearchResult& path) {
    REQUIRE(path.found);
    REQUIRE(path.nodes.size() == path.edges.size() + 1);
    REQUIRE(path.nodes.front() == a);
    REQUIRE(path.nodes.back() == b);
    REQUIRE(path.peakHeap <= g.nodeCount());
    double cost = 0, length = 0;
    for (std::size_t i = 0; i < path.edges.size(); ++i) {
        const auto& e = g.edge(path.edges[i]);
        REQUIRE_FALSE(e.blocked);
        REQUIRE(e.from == path.nodes[i]);
        REQUIRE(e.to == path.nodes[i+1]);
        cost += e.lengthM * 3.6 / e.speedKmh * e.traffic;
        length += e.lengthM;
    }
    REQUIRE(std::abs(path.costS - cost) <= 1e-6);
    REQUIRE(std::abs(path.lengthM - length) <= 1e-6);
}
}

TEST_CASE("N16 to N10 matches all three published benchmarks", "[path][benchmark]") {
    const Graph g = sim::MapLoader::load(DATA_DIR "/campus.json").graph;
    const auto a = g.findNode("N16").value(), b = g.findNode("N10").value();
    struct Expected { Heuristic h; double cost; std::size_t expanded; double rounded; };
    const Expected cases[] = {{Heuristic::Zero,112.50,16,112.5},
                              {Heuristic::Euclidean,112.50,10,112.5},
                              {Heuristic::Manhattan,117.06,9,117.1}};
    for (const auto& expected : cases) {
        const auto path = findPath(g,a,b,expected.h);
        verifyPath(g,a,b,path);
        REQUIRE(std::abs(path.costS - expected.cost) <= 1e-6);
        REQUIRE(std::round(path.costS * 10) / 10 == expected.rounded);
        REQUIRE(path.nodesExpanded == expected.expanded);
        REQUIRE(path.trace.empty());
        const auto traced = findPath(g,a,b,expected.h,true);
        REQUIRE(traced.edges == path.edges);
        REQUIRE(traced.nodes == path.nodes);
        REQUIRE(traced.costS == path.costS);
        REQUIRE(traced.nodesExpanded == path.nodesExpanded);
        REQUIRE(traced.edgesRelaxed == path.edgesRelaxed);
        REQUIRE(traced.peakHeap == path.peakHeap);
        REQUIRE_FALSE(traced.trace.empty());
        REQUIRE(traced.trace.front().node == a);
        REQUIRE(traced.trace.back().node == b);
        REQUIRE(traced.trace.back().type == TraceEvent::Type::Expand);
        std::vector<int> state(g.nodeCount());
        std::size_t open = 0, peak = 0, expanded = 0;
        for (const auto& event : traced.trace) {
            if (event.type == TraceEvent::Type::Discover) {
                REQUIRE(state.at(event.node) == 0);
                state[event.node] = 1;
                ++open;
            } else {
                REQUIRE(state.at(event.node) == 1);
                state[event.node] = 2;
                --open;
                ++expanded;
            }
            peak = std::max(peak,open);
            REQUIRE(event.heapSize == open);
        }
        REQUIRE(expanded == path.nodesExpanded);
        REQUIRE(peak == path.peakHeap);
    }
}

TEST_CASE("Euclidean A* agrees with Dijkstra for all ordered pairs", "[path][all-pairs]") {
    auto g = sim::MapLoader::load(DATA_DIR "/campus.json").graph;
    REQUIRE(g.nodeCount() == 18);
    for (int scenario = 0; scenario < 3; ++scenario) {
        if (scenario == 1) {
            g.setRoadState(g.findRoad("E20").value(), {1,true});
            g.setRoadState(g.findRoad("E25").value(), {3,false});
        }
        if (scenario == 2)
            for (auto id : g.outEdges(0)) g.setRoadState(id,{1,true});
        for (NodeId a = 0; a < g.nodeCount(); ++a)
            for (NodeId b = 0; b < g.nodeCount(); ++b) {
                CAPTURE(scenario,a,b);
                const auto d = findPath(g,a,b,Heuristic::Zero);
                const auto h = findPath(g,a,b,Heuristic::Euclidean);
                REQUIRE(d.found == h.found);
                const bool reachable = scenario != 2 || ((a == 0) == (b == 0));
                REQUIRE(d.found == reachable);
                if (!reachable) {
                    REQUIRE(h.costS == kInf);
                    REQUIRE(h.nodes.empty());
                    REQUIRE(h.edges.empty());
                    continue;
                }
                verifyPath(g,a,b,d);
                verifyPath(g,a,b,h);
                REQUIRE(std::abs(h.costS - d.costS) <= 1e-6);
                REQUIRE(estimate(g,a,b,Heuristic::Euclidean) <= d.costS + 1e-6);
                if (a == b) {
                    REQUIRE(d.costS == 0);
                    REQUIRE(h.nodes.size() == 1);
                    REQUIRE(h.nodesExpanded == 1);
                }
            }
    }
}

TEST_CASE("Search decreases a discovered goal and respects direction", "[path]") {
    Graph g;
    REQUIRE_FALSE(findPath(g,0,0,Heuristic::Zero).found);
    g.addNode({"A","West","gate",{0,0}});
    g.addNode({"B","Center","junction",{1,0}});
    g.addNode({"C","East","gate",{2,0}});
    auto directed = [&](NodeId a, NodeId b, double length, const char* code) {
        Edge e;
        e.code = code; e.from = a; e.to = b; e.lengthM = length; e.speedKmh = 3.6;
        return g.addRoad(e,true);
    };
    const auto direct = directed(0,2,10,"AC");
    const auto first = directed(0,1,1,"AB");
    const auto last = directed(1,2,1,"BC");
    const std::vector<EdgeId> best{first,last};
    for (auto h : {Heuristic::Zero,Heuristic::Euclidean}) {
        auto r = findPath(g,0,2,h);
        REQUIRE(r.edges == best);
        REQUIRE(r.costS == 2);
        REQUIRE(r.edgesRelaxed == 3);
        REQUIRE_FALSE(findPath(g,2,0,h).found);
        REQUIRE_FALSE(findPath(g,0,kNoNode,h).found);
    }
    g.setRoadState(last,{1,true});
    REQUIRE(findPath(g,0,2,Heuristic::Euclidean).costS == 10);
    g.setRoadState(direct,{1,true});
    REQUIRE_FALSE(findPath(g,0,2,Heuristic::Zero).found);
}
