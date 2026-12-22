#include "sim/MapLoader.h"
#include "sim/Simulation.h"
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <cmath>
#include <random>
#include <sstream>

using namespace sim;
using namespace core;

namespace {
// A -> B -> C takes 20 seconds. A -> C takes 40. D is isolated.
Simulation smallMap() {
    Graph g;
    for (NodeId i = 0; i < 4; ++i)
        g.addNode({std::to_string(i),"Node " + std::to_string(i),"gate",{10.0*i,0}});
    auto connect = [&](NodeId a, NodeId b, double length, const char* code) {
        Edge e;
        e.from = a; e.to = b; e.code = code; e.lengthM = length; e.speedKmh = 3.6;
        g.addRoad(e,true);
    };
    connect(0,1,10,"AB");
    connect(1,2,10,"BC");
    connect(0,2,40,"AC");
    Vehicle unit;
    unit.id = 1; unit.callsign = "AMB-1"; unit.atNode = 0;
    Simulation s;
    s.load(std::move(g),{unit});
    return s;
}

void applyEdit(Simulation& s, Command c) {
    s.post(std::move(c));
    s.applyPending();
}

const Vehicle& unit(const Simulation& s, std::uint32_t id = 1) {
    const auto* v = s.units().find(id);
    REQUIRE(v != nullptr);
    return *v;
}
}

TEST_CASE("Paused road edits, undo, redo and clearing change the route immediately", "[sim][history]") {
    auto s = smallMap();
    applyEdit(s,AddIncident{2,1,10});
    const auto& v = unit(s);
    REQUIRE(v.etaS == 20);
    REQUIRE(v.route.size() == 2);
    applyEdit(s,SetRoad{1,{4,false}});
    REQUIRE(v.route.front() == 2);
    REQUIRE(v.etaS == 40);
    REQUIRE(s.history().undoDepth() == 1);
    applyEdit(s,Undo{});
    REQUIRE(v.etaS == 20);
    REQUIRE(s.graph().roadState(1).traffic == 1);
    REQUIRE(s.history().redoDepth() == 1);
    applyEdit(s,Redo{});
    REQUIRE(s.graph().roadState(1).traffic == 4);
    REQUIRE(v.etaS == 40);
    applyEdit(s,Undo{});
    applyEdit(s,SetRoad{0,{1,true}});
    REQUIRE(s.history().redoDepth() == 0);
    REQUIRE(v.etaS == 40);
    applyEdit(s,SetRoad{0,{1,false}});
    REQUIRE(v.etaS == 20);
    REQUIRE(s.timeS() == 0);
    REQUIRE(v.atNode == 0);
}

TEST_CASE("Traffic changes speed mid-edge, blocking reverses and reopening cancels retreat", "[sim][motion]") {
    auto s = smallMap();
    applyEdit(s,AddIncident{2,1,10});
    s.step(4);
    const auto& v = unit(s);
    REQUIRE(v.onEdge == 0);
    REQUIRE(std::abs(v.progress - .4) < 1e-9);
    applyEdit(s,SetRoad{0,{2,false}});
    REQUIRE(v.etaS == 22);
    s.step(2);
    REQUIRE(std::abs(v.progress - .5) < 1e-9);
    applyEdit(s,SetRoad{0,{2,true}});
    REQUIRE(v.retreating);
    REQUIRE(v.atNode == kNoNode);
    REQUIRE(v.onEdge == 0);
    REQUIRE(std::abs(v.progress - .5) < 1e-9);
    REQUIRE(v.route.front() == 2);
    REQUIRE(v.etaS == 50);
    s.step(1);
    REQUIRE(std::abs(v.progress - .45) < 1e-9);
    applyEdit(s,Undo{});
    REQUIRE_FALSE(v.retreating);
    REQUIRE(std::abs(v.progress - .45) < 1e-9);
    REQUIRE(std::abs(v.etaS - 21) < 1e-9);
    REQUIRE(v.route.front() == 1);
    applyEdit(s,Redo{});
    REQUIRE(v.retreating);
    REQUIRE(std::abs(v.etaS - 49) < 1e-9);
    s.step(9);
    REQUIRE(v.atNode == 0);
    REQUIRE(v.onEdge == kNoEdge);
    REQUIRE_FALSE(v.retreating);
    s.step(1);
    REQUIRE(v.onEdge == 2);
    REQUIRE(std::abs(v.progress - .025) < 1e-9);
}

TEST_CASE("Replanning uses the next node, holding retries after a graph change", "[sim][holding]") {
    auto s = smallMap();
    applyEdit(s,AddIncident{2,1,10});
    s.step(3);
    const auto& v = unit(s);
    applyEdit(s,SetRoad{1,{1,true}});
    REQUIRE(v.status == UnitStatus::Holding);
    REQUIRE(v.onEdge == 0);
    REQUIRE_FALSE(v.retreating);
    REQUIRE(v.etaS == kInf);
    REQUIRE(v.route.empty());
    s.step(12);
    REQUIRE(v.atNode == 1);
    REQUIRE(v.status == UnitStatus::Holding);
    applyEdit(s,Undo{});
    REQUIRE(v.status == UnitStatus::EnRoute);
    REQUIRE(v.etaS == 10);
    s.step(12);
    REQUIRE(v.status == UnitStatus::OnScene);
    REQUIRE(v.atNode == 2);
    REQUIRE(v.serviceLeftS == 8);
    s.step(8);
    REQUIRE(v.status == UnitStatus::Idle);
    REQUIRE(v.incidentId == 0);
    REQUIRE(s.incidents().find(1)->resolved);
}

TEST_CASE("A stranded ambulance can still retreat to the start of a blocked edge", "[sim][holding]") {
    auto s = smallMap();
    applyEdit(s,AddIncident{2,3,10});
    s.step(4);
    s.post(SetRoad{0,{1,true}});
    applyEdit(s,SetRoad{2,{1,true}});
    const auto& v = unit(s);
    REQUIRE(v.status == UnitStatus::Holding);
    REQUIRE(v.retreating);
    s.step(5);
    REQUIRE(v.atNode == 0);
    REQUIRE_FALSE(v.retreating);
    applyEdit(s,Undo{});
    REQUIRE(v.status == UnitStatus::EnRoute);
    REQUIRE(v.route.front() == 2);
}

TEST_CASE("FIFO rotates unreachable tickets once and keeps busy-unit ordering", "[sim][fifo]") {
    auto s = smallMap();
    s.post(AddIncident{3,3,5});
    s.post(AddIncident{1,1,1});
    s.post(AddIncident{2,2,2});
    s.applyPending();
    REQUIRE(unit(s).incidentId == 2);
    REQUIRE(s.pending().size() == 2);
    REQUIRE(s.pending().at(0) == 3);
    REQUIRE(s.pending().at(1) == 1);
    s.step(11);
    s.applyPending();
    REQUIRE(unit(s).incidentId == 3);
    REQUIRE(s.pending().at(0) == 1);
    s.step(12);
    s.applyPending();
    REQUIRE(unit(s).status == UnitStatus::Idle);
    REQUIRE(s.pending().size() == 1);
    REQUIRE_FALSE(s.incidents().find(1)->assigned);
    applyEdit(s,AddIncident{2,1,2});
    REQUIRE(unit(s).status == UnitStatus::OnScene);
    REQUIRE(unit(s).incidentId == 4);
    REQUIRE(s.pending().size() == 1);
}

TEST_CASE("Equal-time events retain order and clear restores the original road", "[sim][script]") {
    auto m = MapLoader::load(DATA_DIR "/campus.json");
    const auto id = m.graph.findRoad("E02").value();
    m.graph.setRoadState(id,{1.4,false});
    Simulation s;
    s.load(m.graph,m.units);
    std::istringstream in(R"({"format_version":1,"events":[
        {"t":1,"type":"traffic","edge":"E02","multiplier":2},
        {"t":1,"type":"block","edge":"E02"},
        {"t":1,"type":"accident","id":1,"node":"N01","edge":"E02","multiplier":4,
         "severity":2,"service_s":12,"note":"Crash at gate"},
        {"t":2,"type":"clear","edge":"E02"}]})");
    s.setScript(ScriptLoader::parse(in,m.graph));
    applyEdit(s,AddIncident{0,1,2});
    REQUIRE(s.incidents().contains(2));
    s.step(1);
    REQUIRE(s.graph().edge(id).blocked);
    REQUIRE(s.graph().edge(id).traffic == 4);
    REQUIRE(s.incidents().contains(1));
    REQUIRE(s.incidents().find(1)->severity == 2);
    REQUIRE(std::any_of(s.log().begin(),s.log().end(),[](const LogEntry& e) {
        return e.message == "Crash at gate";
    }));
    s.step(1);
    REQUIRE_FALSE(s.graph().edge(id).blocked);
    REQUIRE(s.graph().edge(id).traffic == 1.4);
    REQUIRE(s.history().undoDepth() == 0);
    s.load(m.graph,m.units);
    REQUIRE(s.timeS() == 0);
    REQUIRE(s.incidents().size() == 0);
    REQUIRE(s.log().empty());
}

TEST_CASE("Invalid event records reject the entire script", "[loader][script]") {
    const auto s = smallMap();
    auto reject = [&](const std::string& rows, const std::string& reason) {
        CAPTURE(rows,reason);
        std::istringstream in("{\"format_version\":1,\"events\":[" + rows + "]}");
        std::string error;
        try { ScriptLoader::parse(in,s.graph()); }
        catch (const std::exception& e) { error = e.what(); }
        REQUIRE(error.find("event") != std::string::npos);
        REQUIRE(error.find(reason) != std::string::npos);
    };
    reject(R"({"t":0,"type":"block","edge":"missing"})","missing");
    reject(R"({"t":0,"type":"traffic","edge":"AB","multiplier":0.9})","multiplier");
    reject(R"({"t":0,"type":"traffic","edge":"AB","multiplier":true})","multiplier");
    reject(R"({"t":2,"type":"block","edge":"AB"},{"t":1,"type":"clear","edge":"AB"})","time order");
    reject(R"({"t":0,"type":"incident","id":1,"node":"2","severity":4,"service_s":5})","severity");
    reject(R"({"t":0,"type":"incident","id":1,"node":"2","severity":2,"service_s":-1})","service_s");
    const std::string row = R"({"t":1,"type":"incident","id":7,"node":"1","severity":2,"service_s":2})";
    reject(row + "," + row,"duplicate");
}

TEST_CASE("The campus demo dispatches by ETA, detours, queues and clears both roads", "[sim][demo]") {
    auto m = MapLoader::load(DATA_DIR "/campus.json");
    Simulation s;
    s.load(m.graph,m.units);
    s.setScript(ScriptLoader::load(DATA_DIR "/demo_events.json",s.graph()));
    auto has = [&](unsigned id, const std::string& road) {
        for (auto e : unit(s,id).route) if (s.graph().edge(e).code == road) return true;
        return false;
    };
    int ticks = 0;
    auto until = [&](int seconds) {
        while (ticks < 10*seconds) { s.step(.1); ++ticks; }
    };
    until(1);
    REQUIRE(unit(s).incidentId == 101);
    REQUIRE(std::abs(unit(s).etaS + .1 - 99.6) < .05);
    REQUIRE(has(1,"E20"));
    until(25);
    REQUIRE(s.graph().edge(unit(s).onEdge).code == "E06");
    REQUIRE_FALSE(has(1,"E20"));
    REQUIRE(has(1,"E21"));
    REQUIRE(has(1,"E23"));
    until(30);
    REQUIRE(unit(s,2).incidentId == 102);
    REQUIRE(has(2,"E25"));
    until(40);
    REQUIRE(s.pending().size() == 1);
    REQUIRE(s.pending().at(0) == 103);
    until(50);
    REQUIRE_FALSE(has(2,"E25"));
    REQUIRE(has(2,"E30"));
    until(135);
    REQUIRE(unit(s).status == UnitStatus::OnScene);
    until(165);
    REQUIRE(unit(s).incidentId == 103);
    REQUIRE(s.pending().empty());
    until(200);
    REQUIRE_FALSE(s.graph().edge(s.graph().findRoad("E20").value()).blocked);
    REQUIRE(s.graph().edge(s.graph().findRoad("E25").value()).traffic == 1);
    until(220);
    for (unsigned id : {101u,102u,103u}) REQUIRE(s.incidents().find(id)->resolved);
    REQUIRE(s.history().undoDepth() == 0);
    REQUIRE(s.history().redoDepth() == 0);
}

TEST_CASE("Ten simulated minutes of road edits preserve route continuity and ETA", "[sim][random]") {
    const auto m = MapLoader::load(DATA_DIR "/campus.json");
    Simulation s;
    s.load(m.graph,m.units);
    std::mt19937 rng(1337);
    for (int tick = 0; tick < 6000; ++tick) {
        CAPTURE(tick);
        if (tick % 200 == 0) s.post(AddIncident{NodeId(rng() % 18),2,5});
        switch (rng() % 10) {
        case 0: s.post(Undo{}); break;
        case 1: s.post(Redo{}); break;
        default: s.post(SetRoad{EdgeId(rng()%62), {1.0 + rng()%3, rng()%5 == 0}});
        }
        s.step(.1);
        REQUIRE(s.log().size() <= 4096);
        const auto& g = s.graph();
        s.units().forEach([&](auto, const Vehicle& v) {
            REQUIRE(v.progress >= 0);
            REQUIRE(v.progress <= 1);
            double eta = 0;
            NodeId at = v.atNode;
            if (v.onEdge != kNoEdge) {
                const auto& e = g.edge(v.onEdge);
                REQUIRE(at == kNoNode);
                REQUIRE(v.retreating == e.blocked);
                at = v.retreating ? e.from : e.to;
                eta = (v.retreating ? v.progress : 1-v.progress)*e.lengthM*3.6/e.speedKmh*e.traffic;
            }
            REQUIRE(at < g.nodeCount());
            for (auto id : v.route) {
                REQUIRE(g.edge(id).from == at);
                REQUIRE_FALSE(g.edge(id).blocked);
                eta += g.travelTime(id);
                at = g.edge(id).to;
            }
            if (v.status == UnitStatus::Holding) {
                REQUIRE(v.route.empty());
                REQUIRE(v.etaS == kInf);
            } else {
                REQUIRE(std::abs(eta - v.etaS) < 1e-6);
                if (v.incidentId) REQUIRE(at == s.incidents().find(v.incidentId)->node);
            }
        });
    }
}

TEST_CASE("An edit exactly at a junction does not reverse a stationary unit", "[sim][motion]") {
    auto s = smallMap();
    applyEdit(s,AddIncident{2,1,10});
    for (int i = 0; i < 100; ++i) s.step(0.1);
    const auto& v = unit(s);
    REQUIRE(v.atNode == 1);
    REQUIRE(v.onEdge == kNoEdge);
    REQUIRE(v.progress == 0);
    applyEdit(s,SetRoad{1,{1,true}});
    REQUIRE_FALSE(v.retreating);
    REQUIRE(v.status == UnitStatus::Holding);
    applyEdit(s,Undo{});
    REQUIRE(v.etaS == 10);
}
