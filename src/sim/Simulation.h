// src/sim/Simulation.h
#pragma once
#include "Model.h"
#include "ScriptLoader.h"
#include "UndoManager.h"
#include "core/CircularQueue.h"
#include "core/HashMap.h"
#include <utility>

namespace sim {
struct LogEntry { double timeS; std::string message; };

class Simulation {
public:
    void load(core::Graph graph, std::vector<Vehicle> units);
    void post(Command c) { commands_.push(std::move(c)); }
    void applyPending();          // commands, replans, dispatch; runs while paused
    void step(double dtS);        // advances simulated time

    const core::Graph& graph() const { return graph_; }
    const core::HashMap<std::uint32_t, Vehicle>& units() const { return units_; }
    const core::HashMap<std::uint32_t, Incident>& incidents() const { return incidents_; }
    const core::CircularQueue<std::uint32_t>& pending() const { return pending_; }
    const UndoManager& history() const { return history_; }
    double timeS() const { return timeS_; }
    void setHeuristic(core::Heuristic h) { heuristic_ = h; }

    void setScript(std::vector<ScriptEvent> events);
    const std::vector<LogEntry>& log() const { return log_; }
    core::EdgeState initialState(core::EdgeId e) const { return initial_.at(e); }

private:
    void replanAll();
    void dispatchPending();
    void advance(Vehicle& v, double dtS);

    void fire(const ScriptEvent& event);
    void addIncident(std::uint32_t id, core::NodeId node, int severity, double serviceS);
    void arrive(Vehicle& v);
    void writeLog(std::string message);
    void logRoad(core::EdgeId id);

    core::Graph graph_;
    core::HashMap<std::uint32_t, Vehicle> units_;
    core::HashMap<std::uint32_t, Incident> incidents_;
    core::CircularQueue<std::uint32_t> pending_;   // incident ids
    core::CircularQueue<Command> commands_;
    UndoManager history_;
    core::Heuristic heuristic_ = core::Heuristic::Euclidean;
    std::uint64_t seenVersion_ = 0;
    double timeS_ = 0.0;

    std::vector<core::EdgeState> initial_;
    std::vector<ScriptEvent> script_;
    std::size_t nextEvent_ = 0;
    core::HashMap<std::uint32_t, bool> reservedIds_;
    std::uint32_t nextId_ = 1;
    std::vector<LogEntry> log_;
    std::vector<std::uint32_t> newTickets_;
    core::Heuristic plannedWith_ = core::Heuristic::Euclidean;
};
}
