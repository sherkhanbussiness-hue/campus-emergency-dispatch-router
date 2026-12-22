#include "core/Graph.h"
#include "sim/MapLoader.h"
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <limits>
#include <sstream>
#include <stdexcept>

using namespace core;

TEST_CASE("Campus has dense nodes, reciprocal twins and two stationed units", "[graph][loader]") {
    const auto map = sim::MapLoader::load(DATA_DIR "/campus.json");
    const Graph& g = map.graph;
    REQUIRE(g.nodeCount() == 18);
    REQUIRE(g.edgeCount() == 62);
    REQUIRE(map.units.size() == 2);
    REQUIRE(map.units[0].atNode == g.findNode("N07").value());
    REQUIRE(map.units[1].atNode == g.findNode("Security Office").value());
    REQUIRE(g.findNode("N10") == g.findNode("Girls Hostel"));
    REQUIRE_FALSE(g.findNode("absent").has_value());
    REQUIRE_FALSE(g.findRoad("E99").has_value());
    REQUIRE(g.nearestNode({81,219}) == g.findNode("N16").value());
    REQUIRE(std::abs(g.maxSpeedMps() - 40.0 / 3.6) < 1e-10);
    std::vector<int> seen(g.edgeCount(), 0);
    for (NodeId n = 0; n < g.nodeCount(); ++n) {
        for (auto id : g.outEdges(n)) {
            const auto& e = g.edge(id);
            ++seen.at(id);
            REQUIRE(e.from == n);
            REQUIRE(e.twin != kNoEdge);
            REQUIRE(g.edge(e.twin).twin == id);
            REQUIRE(g.edge(e.twin).from == e.to);
            REQUIRE(g.edge(e.twin).to == n);
            REQUIRE(g.findRoad(e.code).value() == std::min(id, e.twin));
        }
    }
    for (int count : seen) REQUIRE(count == 1);
}

TEST_CASE("Twin edits are atomic, versioned and measured in seconds", "[graph]") {
    auto g = sim::MapLoader::load(DATA_DIR "/campus.json").graph;
    const auto a = g.findRoad("E07").value(), b = g.edge(a).twin;
    const auto version = g.version();
    REQUIRE(std::abs(g.travelTime(a) - 20.79) < 1e-8);
    g.setRoadState(b, {2.5,true});
    REQUIRE(g.version() == version + 1);
    REQUIRE(g.travelTime(a) == kInf);
    REQUIRE(g.travelTime(b) == kInf);
    REQUIRE(g.roadState(a).traffic == 2.5);
    g.setRoadState(a, {2.5,false});
    REQUIRE(g.version() == version + 2);
    REQUIRE(std::abs(g.travelTime(b) - 51.975) < 1e-8);
    for (double bad : {0.99, kInf, std::numeric_limits<double>::quiet_NaN()}) {
        REQUIRE_THROWS_AS(g.setRoadState(a, {bad,true}), std::invalid_argument);
        REQUIRE(g.version() == version + 2);
        REQUIRE_FALSE(g.edge(b).blocked);
        REQUIRE(g.edge(a).traffic == 2.5);
    }
}

TEST_CASE("One-way edges and invalid topology", "[graph]") {
    Graph g;
    REQUIRE(g.nearestNode({0,0}) == kNoNode);
    g.addNode({"A","Alpha","gate",{0,0}});
    g.addNode({"B","Beta","gate",{3,4}});
    REQUIRE_THROWS(g.addNode({"A","Gamma","gate",{}}));
    REQUIRE_THROWS(g.addNode({"C","Beta","gate",{}}));
    REQUIRE_THROWS(g.addNode({"Alpha","Gamma","gate",{}}));
    REQUIRE(g.nodeCount() == 2);
    Edge e;
    e.code = "AB"; e.from = 0; e.to = 1; e.lengthM = 4;
    REQUIRE_THROWS(g.addRoad(e,true));
    e.lengthM = 5; e.speedKmh = 0;
    REQUIRE_THROWS(g.addRoad(e,true));
    e.speedKmh = 36; e.to = 0;
    REQUIRE_THROWS(g.addRoad(e,true));
    e.to = 9;
    REQUIRE_THROWS(g.addRoad(e,true));
    REQUIRE(g.edgeCount() == 0);
    e.to = 1;
    const auto id = g.addRoad(e,true);
    REQUIRE(g.edge(id).twin == kNoEdge);
    REQUIRE(g.outEdges(1).empty());
    REQUIRE(g.travelTime(id) == 0.5);
    REQUIRE_THROWS(g.addRoad(e,false));
    REQUIRE(g.edgeCount() == 1);
}

TEST_CASE("Loader defaults and one-way schema", "[loader]") {
    std::istringstream in(R"({"format_version":1,"coordinate_unit":"metre","name":"Test",
        "nodes":[{"id":"a","name":"West","x":0,"y":0,"type":"gate"},
                 {"id":"b","name":"East","x":3,"y":4,"type":"gate"}],
        "edges":[{"id":"r","from":"a","to":"b","length_m":5,"oneway":true}],"units":[]})");
    const auto map = sim::MapLoader::parse(in);
    REQUIRE(map.graph.edgeCount() == 1);
    const auto& e = map.graph.edge(0);
    REQUIRE(e.name == "r");
    REQUIRE(e.speedKmh == 30);
    REQUIRE(e.traffic == 1);
    REQUIRE(e.capacity == 0);
    REQUIRE_FALSE(e.blocked);
}

TEST_CASE("Malformed maps identify the record and never replace the loaded map", "[loader]") {
    std::ifstream file(DATA_DIR "/campus.json");
    REQUIRE(file.good());
    const std::string source((std::istreambuf_iterator<char>(file)), {});
    auto live = sim::MapLoader::load(DATA_DIR "/campus.json");
    auto reject = [&](std::string before, std::string after, std::string label) {
        CAPTURE(before, after, label);
        auto text = source;
        const auto pos = text.find(before);
        REQUIRE(pos != std::string::npos);
        text.replace(pos, before.size(), after);
        std::istringstream in(text);
        std::string error;
        try { live = sim::MapLoader::parse(in); }
        catch (const std::exception& e) { error = e.what(); }
        REQUIRE(error.find(label) != std::string::npos);
        REQUIRE(live.graph.edgeCount() == 62);
        REQUIRE(live.units.size() == 2);
        REQUIRE(live.graph.edge(live.graph.findRoad("E07").value()).lengthM == 231);
    };
    reject("231,", "200,", "edge E07");
    reject("231,", "false,", "edge E07");
    reject("231,", "2oops,", "edges[6]");
    reject("231,", "231, \"length_m\": 231,", "edges[6]");
    reject("\"from\": \"N01\"", "\"from\": \"N99\"", "edge E01");
    reject("\"from\": \"N01\"", "\"from\": \"Main Gate\"", "edge E01");
    reject("N02", "N01", "node N01");
    reject("Gate Roundabout", "Main Gate", "node N02");
    reject("E02", "E01", "edge E01");
    reject("\"id\": 2", "\"id\": 1", "unit 1");
    reject("\"id\": 2", "\"id\": 4294967296", "unit 4294967296");
    reject("\"base\": \"N16\"", "\"base\": \"N99\"", "unit 2");
    reject("\"gate\"", "\"unknown\"", "node N01");
    reject("\"speed_kmh\": 40", "\"speed_kmh\": 0", "edge E01");
    reject("\"traffic\": 1.0", "\"traffic\": 0.9", "edge E01");
    reject("\"metre\"", "\"feet\"", "coordinate_unit");
    reject("\"format_version\": 1", "\"format_version\": 2", "format_version");
}
