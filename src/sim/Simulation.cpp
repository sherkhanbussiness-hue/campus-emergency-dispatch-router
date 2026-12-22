#include "Simulation.h"
#include "Dispatcher.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace sim {
namespace {
constexpr double kEpsilon = 1e-9;

std::string decimal(double value) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(1) << value;
    return out.str();
}

double unblockedTime(const core::Edge& e) {
    return e.lengthM / (e.speedKmh / 3.6) * e.traffic;
}
}

void Simulation::load(core::Graph graph, std::vector<Vehicle> units) {
    Simulation fresh;
    fresh.heuristic_ = fresh.plannedWith_ = heuristic_;
    fresh.graph_ = std::move(graph);
    fresh.seenVersion_ = fresh.graph_.version();
    for (core::EdgeId i = 0; i < fresh.graph_.edgeCount(); ++i)
        fresh.initial_.push_back(fresh.graph_.roadState(i));
    for (auto& unit : units) {
        const auto id = unit.id;
        if (unit.atNode >= fresh.graph_.nodeCount() || unit.onEdge != core::kNoEdge ||
            unit.status != UnitStatus::Idle || unit.incidentId != 0)
            throw std::invalid_argument("unit " + std::to_string(id) + ": invalid starting state");
        if (!fresh.units_.insert(id, std::move(unit)))
            throw std::invalid_argument("duplicate unit id " + std::to_string(id));
    }
    *this = std::move(fresh);
}

void Simulation::setScript(std::vector<ScriptEvent> events) {
    ScriptLoader::validate(events, graph_);
    core::HashMap<std::uint32_t, bool> reserved;
    for (const auto& e : events) {
        if (!e.createsIncident()) continue;
        const auto id = e.incident.id;
        if (incidents_.contains(id))
            throw std::invalid_argument("event id " + std::to_string(id) + " already exists");
        reserved.insert(id, true);
    }
    reservedIds_ = std::move(reserved);
    script_ = std::move(events);
    nextEvent_ = 0;
}

void Simulation::writeLog(std::string message) {
    // Batch eviction bounds the live event panel during long editing sessions.
    constexpr std::size_t limit = 4096;
    if (log_.size() >= limit) log_.erase(log_.begin(), log_.begin() + limit / 4);
    log_.push_back({timeS_, std::move(message)});
}

void Simulation::logRoad(core::EdgeId id) {
    const auto& road = graph_.edge(id);
    writeLog(road.code + " " + road.name + (road.blocked ? " blocked" : " open") +
             ", traffic x" + decimal(road.traffic));
}

void Simulation::addIncident(std::uint32_t id, core::NodeId node, int severity, double serviceS) {
    if (!id || node >= graph_.nodeCount() || severity < 1 || severity > 3 ||
        !std::isfinite(serviceS) || serviceS < 0.0)
        throw std::invalid_argument("invalid incident #" + std::to_string(id));
    if (!incidents_.insert(id, Incident{id, node, severity, serviceS, timeS_}))
        throw std::invalid_argument("duplicate incident #" + std::to_string(id));
    pending_.push(id);
    newTickets_.push_back(id);
    writeLog("Incident #" + std::to_string(id) + " at " + graph_.node(node).name);
}

void Simulation::fire(const ScriptEvent& event) {
    using Type = ScriptEvent::Type;
    if (!event.note.empty()) writeLog(event.note);
    if (event.type != Type::Incident) {
        auto state = graph_.roadState(event.edge);
        if (event.type == Type::Block) state.blocked = true;
        else if (event.type == Type::Clear) state = initial_.at(event.edge);
        else state.traffic = event.multiplier;
        graph_.setRoadState(event.edge, state);
        logRoad(event.edge);
    }
    if (event.createsIncident()) {
        const auto& i = event.incident;
        addIncident(i.id, i.node, i.severity, i.serviceS);
    }
}

void Simulation::applyPending() {
    while (auto cmd = commands_.pop()) {
        if (const auto* i = std::get_if<AddIncident>(&*cmd)) {
            while (nextId_ && (reservedIds_.contains(nextId_) || incidents_.contains(nextId_)))
                ++nextId_;
            if (!nextId_) throw std::overflow_error("no incident ids left");
            addIncident(nextId_, i->node, i->severity, i->serviceS);
            ++nextId_;
        } else if (const auto* edit = std::get_if<SetRoad>(&*cmd)) {
            history_.apply(graph_, edit->edge, edit->state);
            logRoad(edit->edge);
        } else if (std::holds_alternative<Undo>(*cmd)) {
            if (history_.undo(graph_)) writeLog("Road edit undone");
        } else if (std::holds_alternative<Redo>(*cmd)) {
            if (history_.redo(graph_)) writeLog("Road edit redone");
        }
    }
    if (seenVersion_ != graph_.version() || plannedWith_ != heuristic_) {
        replanAll();
        seenVersion_ = graph_.version();
        plannedWith_ = heuristic_;
    }
    dispatchPending();
}

void Simulation::arrive(Vehicle& v) {
    const auto& incident = *incidents_.find(v.incidentId);
    v.status = UnitStatus::OnScene;
    v.etaS = 0.0;
    v.serviceLeftS = incident.serviceS;
    writeLog(v.callsign + " arrived at " + graph_.node(incident.node).name);
}

void Simulation::dispatchPending() {
    if (pending_.empty()) return;
    std::size_t idle = 0;
    units_.forEach([&](std::uint32_t, const Vehicle& v) {
        if (v.status == UnitStatus::Idle) ++idle;
    });

    // Bound the pass even when every ticket is unreachable.
    const auto count = pending_.size();
    for (std::size_t i = 0; i < count && idle > 0; ++i) {
        const auto id = *pending_.pop();
        auto& incident = *incidents_.find(id);
        auto choice = Dispatcher::choose(graph_, units_, incident, heuristic_);
        if (!choice) {
            pending_.push(id);
            continue;
        }
        auto& v = *units_.find(choice->unitId);
        --idle;
        incident.assigned = true;
        v.incidentId = id;
        v.status = UnitStatus::EnRoute;
        v.etaS = choice->path.costS;
        v.route = std::move(choice->path.edges);
        writeLog(v.callsign + " dispatched to #" + std::to_string(id) +
                 ", ETA " + decimal(v.etaS) + " s");
        if (v.atNode == incident.node) arrive(v);
    }

    for (auto id : newTickets_) {
        if (incidents_.find(id)->assigned) continue;
        const std::string why = idle ? "No idle unit can reach the scene. " : "All units are busy. ";
        writeLog(why + "Incident #" + std::to_string(id) + " is queued.");
    }
    newTickets_.clear();
}

void Simulation::replanAll() {
    const auto h = heuristic_ == core::Heuristic::Manhattan
                 ? core::Heuristic::Euclidean : heuristic_;
    units_.forEach([&](std::uint32_t, Vehicle& v) {
        if (v.status != UnitStatus::EnRoute && v.status != UnitStatus::Holding) return;
        const auto target = incidents_.find(v.incidentId)->node;
        auto start = v.atNode;
        double remaining = 0.0;
        if (v.onEdge != core::kNoEdge) {
            const auto& road = graph_.edge(v.onEdge);
            if (v.retreating != road.blocked)
                writeLog(v.callsign + (road.blocked ? " retreating on " : " continuing on ") + road.code);
            v.retreating = road.blocked;
            start = v.retreating ? road.from : road.to;
            remaining = (v.retreating ? v.progress : 1.0 - v.progress) * unblockedTime(road);
        }
        auto path = core::findPath(graph_, start, target, h);
        v.route = std::move(path.edges);
        if (!path.found) {
            if (v.status != UnitStatus::Holding)
                writeLog(v.callsign + " has no route to " + graph_.node(target).name +
                         ". Clear a road to resume.");
            v.status = UnitStatus::Holding;
            v.etaS = core::kInf;
            return;
        }
        v.status = UnitStatus::EnRoute;
        v.etaS = remaining + path.costS;
        writeLog(v.callsign + " replanned, ETA " + decimal(v.etaS) + " s");
        if (v.atNode == target) arrive(v);
    });
}

void Simulation::advance(Vehicle& v, double dtS) {
    if (v.status != UnitStatus::EnRoute && v.status != UnitStatus::Holding) return;
    double left = dtS;
    while (left > 0.0) {
        if (v.onEdge == core::kNoEdge) {
            if (v.status == UnitStatus::Holding || v.route.empty()) return;
            v.onEdge = v.route.front();
            v.route.erase(v.route.begin());
            v.atNode = core::kNoNode;
            v.progress = 0.0;
        }

        // A holding unit already mid-road must still reach its safe endpoint.
        const auto& road = graph_.edge(v.onEdge);
        const double duration = v.retreating ? unblockedTime(road) : graph_.travelTime(v.onEdge);
        const double untilNode = (v.retreating ? v.progress : 1.0 - v.progress) * duration;
        const double elapsed = std::min(left, untilNode);
        if (v.status == UnitStatus::EnRoute) v.etaS = std::max(0.0, v.etaS - elapsed);
        if (left + kEpsilon < untilNode) {
            v.progress += (v.retreating ? -left : left) / duration;
            return;
        }

        left -= elapsed;
        // A rounding residue at a tick boundary must not enter the next edge.
        if (left < kEpsilon) left = 0.0;
        v.atNode = v.retreating ? road.from : road.to;
        v.onEdge = core::kNoEdge;
        v.retreating = false;
        v.progress = 0.0;
        if (v.atNode == incidents_.find(v.incidentId)->node) {
            arrive(v);
            // The timer pass subtracts a full tick. Credit the part spent driving.
            v.serviceLeftS += dtS - left;
            return;
        }
    }
}

void Simulation::step(double dtS) {
    if (!std::isfinite(dtS) || dtS < 0.0 || !std::isfinite(timeS_ + dtS))
        throw std::invalid_argument("invalid simulation time step");
    timeS_ += dtS;
    while (nextEvent_ < script_.size() && script_[nextEvent_].t <= timeS_ + kEpsilon) {
        fire(script_[nextEvent_]);
        ++nextEvent_;
    }
    applyPending();
    units_.forEach([&](std::uint32_t, Vehicle& v) { advance(v, dtS); });
    units_.forEach([&](std::uint32_t, Vehicle& v) {
        if (v.status != UnitStatus::OnScene) return;
        v.serviceLeftS = std::max(0.0, v.serviceLeftS - dtS);
        if (v.serviceLeftS > kEpsilon) return;
        incidents_.find(v.incidentId)->resolved = true;
        writeLog(v.callsign + " resolved #" + std::to_string(v.incidentId) + " and is idle");
        v.status = UnitStatus::Idle;
        v.serviceLeftS = 0.0;
        v.incidentId = 0;
    });
}
}
