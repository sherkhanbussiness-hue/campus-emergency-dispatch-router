#include "ScriptLoader.h"
#include "MapLoader.h"
#include <nlohmann/json.hpp>
#include <cmath>
#include <fstream>
#include <utility>

namespace sim {
using Json = nlohmann::json;
using detail::field;
using Type = ScriptEvent::Type;

std::vector<ScriptEvent> ScriptLoader::load(const std::filesystem::path& path,
                                            const core::Graph& graph) {
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("Cannot open script " + path.u8string());
    return parse(input, graph);
}

std::vector<ScriptEvent> ScriptLoader::parse(std::istream& input, const core::Graph& graph) {
    const auto doc = detail::readDocument<Json>(input);
    std::vector<ScriptEvent> events;
    detail::records(doc, "events", "event", [&](const Json& row) {
        ScriptEvent e;
        e.t = field<double>(row, "t");
        const auto type = field<std::string>(row, "type");
        if (type == "incident") e.type = Type::Incident;
        else if (type == "block") e.type = Type::Block;
        else if (type == "traffic") e.type = Type::Traffic;
        else if (type == "accident") e.type = Type::Accident;
        else if (type == "clear") e.type = Type::Clear;
        else throw std::runtime_error("unknown type " + type);

        if (row.contains("note")) e.note = field<std::string>(row, "note");
        if (e.type != Type::Incident) {
            const auto code = field<std::string>(row, "edge");
            const auto id = graph.findRoad(code);
            if (!id) throw std::runtime_error("unknown road id " + code);
            e.edge = *id;
        }
        if (e.type == Type::Traffic || e.type == Type::Accident)
            e.multiplier = field<double>(row, "multiplier");
        if (e.createsIncident()) {
            e.incident.id = field<std::uint32_t>(row, "id");
            e.incident.node = detail::nodeId(graph, field<std::string>(row, "node"));
            e.incident.severity = field<int>(row, "severity");
            e.incident.serviceS = field<double>(row, "service_s");
        }
        events.push_back(std::move(e));
    });
    validate(events, graph);
    return events;
}

void ScriptLoader::validate(const std::vector<ScriptEvent>& events, const core::Graph& graph) {
    core::HashMap<std::uint32_t, bool> ids;
    double previous = 0.0;
    for (std::size_t i = 0; i < events.size(); ++i) {
        const auto& e = events[i];
        const auto& ticket = e.incident;
        std::string label = "event [" + std::to_string(i) + "]";
        if (e.createsIncident()) label += " id " + std::to_string(ticket.id);
        if (!std::isfinite(e.t) || e.t < previous)
            throw std::runtime_error(label + ": t must be nonnegative and in time order");
        previous = e.t;
        if (e.type != Type::Incident) {
            if (e.edge >= graph.edgeCount()) throw std::runtime_error(label + ": invalid edge");
            const auto& road = graph.edge(e.edge);
            label += " edge " + road.code;
            if (e.type == Type::Traffic || e.type == Type::Accident) {
                const auto seconds = road.lengthM / (road.speedKmh / 3.6) * e.multiplier;
                if (e.multiplier < 1.0 || !std::isfinite(seconds))
                    throw std::runtime_error(label + ": multiplier must be >= 1 with finite travel time");
            }
        }
        if (e.createsIncident()) {
            if (ticket.id == 0 || !ids.insert(ticket.id, true))
                throw std::runtime_error(label + ": zero or duplicate incident id");
            if (ticket.node >= graph.nodeCount()) throw std::runtime_error(label + ": invalid node");
            if (ticket.severity < 1 || ticket.severity > 3)
                throw std::runtime_error(label + ": severity must be 1, 2 or 3");
            if (!std::isfinite(ticket.serviceS) || ticket.serviceS < 0.0)
                throw std::runtime_error(label + ": service_s must be finite and nonnegative");
        }
    }
}
}
