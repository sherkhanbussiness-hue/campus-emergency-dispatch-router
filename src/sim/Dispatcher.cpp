#include "Dispatcher.h"
#include <utility>

namespace sim {
std::optional<Assignment> Dispatcher::choose(
    const core::Graph& graph,
    const core::HashMap<std::uint32_t, Vehicle>& units,
    const Incident& incident, core::Heuristic h) {
    // Manhattan is reserved for the comparison panel.
    if (h == core::Heuristic::Manhattan) h = core::Heuristic::Euclidean;
    std::optional<Assignment> best;
    units.forEach([&](std::uint32_t id, const Vehicle& unit) {
        if (unit.status != UnitStatus::Idle) return;
        auto route = core::findPath(graph, unit.atNode, incident.node, h);
        if (!route.found) return;
        if (!best || route.costS < best->path.costS ||
            (route.costS == best->path.costS && id < best->unitId))
            best = Assignment{id, std::move(route)};
    });
    return best;
}
}
