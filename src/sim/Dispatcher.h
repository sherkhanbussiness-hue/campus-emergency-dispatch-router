#pragma once
#include "Model.h"
#include <optional>

namespace sim {
struct Assignment {
    std::uint32_t unitId;
    core::SearchResult path;
};

class Dispatcher {
public:
    static std::optional<Assignment> choose(
        const core::Graph& graph,
        const core::HashMap<std::uint32_t, Vehicle>& units,
        const Incident& incident, core::Heuristic h = core::Heuristic::Euclidean);
};
}
