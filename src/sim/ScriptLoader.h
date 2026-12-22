#pragma once
#include "Model.h"
#include <filesystem>
#include <istream>

namespace sim {
struct ScriptEvent {
    enum class Type { Incident, Block, Traffic, Accident, Clear };
    double t = 0.0;
    Type type = Type::Incident;
    core::EdgeId edge = core::kNoEdge;
    double multiplier = 1.0;
    Incident incident;
    std::string note;

    bool createsIncident() const {
        return type == Type::Incident || type == Type::Accident;
    }
};

class ScriptLoader {
public:
    static std::vector<ScriptEvent> load(const std::filesystem::path& path,
                                         const core::Graph& graph);
    static std::vector<ScriptEvent> parse(std::istream& input, const core::Graph& graph);
    static void validate(const std::vector<ScriptEvent>& events, const core::Graph& graph);
};
}
