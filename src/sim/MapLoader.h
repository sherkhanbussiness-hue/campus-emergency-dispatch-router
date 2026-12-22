#pragma once
#include "Model.h"
#include <filesystem>
#include <istream>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace sim {
struct MapData {
    std::string name;
    core::Graph graph;
    std::vector<Vehicle> units;
};

class MapLoader {
public:
    static MapData load(const std::filesystem::path& path);
    static MapData parse(std::istream& input);
};

// Shared by the map and script readers. JSON remains a private build dependency.
namespace detail {
template<class Json>
Json readDocument(std::istream& input) {
    using Event = typename Json::parse_event_t;
    std::vector<core::HashMap<std::string, bool>> keys;
    std::string section, location = "root";
    std::size_t index = 0;
    auto check = [&](int depth, Event event, Json& item) {
        if (event == Event::object_start) {
            keys.emplace_back();
            if (depth == 2) location = section + "[" + std::to_string(index++) + "]";
        } else if (event == Event::key) {
            const auto key = item.template get<std::string>();
            if (depth == 1) {
                section = location = key;
                index = 0;
            }
            if (!keys.back().insert(key, true))
                throw std::runtime_error(location + ": duplicate field " + key);
        } else if (event == Event::object_end) {
            keys.pop_back();
        }
        return true;
    };
    try {
        Json doc = Json::parse(input, check);
        if (!doc.is_object()) throw std::runtime_error("expected a JSON object");
        if (!doc.contains("format_version") || !doc.at("format_version").is_number_integer()
            || doc.at("format_version") != 1)
            throw std::runtime_error("format_version must be 1");
        return doc;
    } catch (const typename Json::exception& e) {
        throw std::runtime_error(location + ": " + e.what());
    }
}

template<class T, class Json>
T field(const Json& row, const char* key) {
    if (!row.contains(key)) throw std::runtime_error(std::string("missing ") + key);
    const auto& v = row.at(key);
    if constexpr (std::is_same_v<T, std::string>) {
        if (!v.is_string()) throw std::runtime_error(std::string(key) + " must be a string");
    } else if constexpr (std::is_same_v<T, bool>) {
        if (!v.is_boolean()) throw std::runtime_error(std::string(key) + " must be boolean");
    } else if constexpr (std::is_integral_v<T>) {
        static_assert(sizeof(T) <= 4, "Loader integer fields are at most 32 bits");
        if (!v.is_number_integer() || v.template get<double>() < (std::numeric_limits<T>::min)()
            || v.template get<double>() > (std::numeric_limits<T>::max)())
            throw std::runtime_error(std::string(key) + " must be an integer in range");
    } else {
        if (!v.is_number()) throw std::runtime_error(std::string(key) + " must be a number");
    }
    return v.template get<T>();
}

template<class Json, class F>
void records(const Json& doc, const char* section, const char* kind, F visit) {
    if (!doc.contains(section) || !doc.at(section).is_array())
        throw std::runtime_error(std::string(section) + " must be an array");
    std::size_t index = 0;
    for (const auto& row : doc.at(section)) {
        std::string label = std::string(kind) + " ";
        if (row.contains("id") && row.at("id").is_string() &&
            !row.at("id").template get_ref<const std::string&>().empty())
            label += field<std::string>(row, "id");
        else if (row.contains("id") && row.at("id").is_number_integer())
            label += row.at("id").dump();
        else label += "[" + std::to_string(index) + "]";
        try {
            if (!row.is_object()) throw std::runtime_error("expected an object");
            visit(row);
        } catch (const std::exception& e) {
            throw std::runtime_error(label + ": " + e.what());
        }
        ++index;
    }
}

inline core::NodeId nodeId(const core::Graph& graph, const std::string& code) {
    const auto id = graph.findNode(code);
    if (!id || graph.node(*id).code != code)
        throw std::runtime_error("unknown node id " + code);
    return *id;
}
}
}
