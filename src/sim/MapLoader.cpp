#include "MapLoader.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <utility>

namespace sim {
using Json = nlohmann::json;
using detail::field;

MapData MapLoader::load(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("Cannot open map " + path.u8string());
    return parse(input);
}

MapData MapLoader::parse(std::istream& input) {
    const auto doc = detail::readDocument<Json>(input);
    MapData map;
    map.name = field<std::string>(doc, "name");
    if (map.name.empty()) throw std::runtime_error("map name must be nonempty");
    if (field<std::string>(doc, "coordinate_unit") != "metre")
        throw std::runtime_error("coordinate_unit must be metre");

    detail::records(doc, "nodes", "node", [&](const Json& row) {
        core::Node n;
        n.code = field<std::string>(row, "id");
        n.name = field<std::string>(row, "name");
        n.type = field<std::string>(row, "type");
        n.pos = {field<double>(row, "x"), field<double>(row, "y")};
        if (n.type != "junction" && n.type != "building" && n.type != "medical" &&
            n.type != "security" && n.type != "residence" && n.type != "parking" &&
            n.type != "gate")
            throw std::runtime_error("unknown type " + n.type);
        map.graph.addNode(std::move(n));
    });

    detail::records(doc, "edges", "edge", [&](const Json& row) {
        core::Edge e;
        e.code = field<std::string>(row, "id");
        e.name = row.contains("name") ? field<std::string>(row, "name") : e.code;
        e.from = detail::nodeId(map.graph, field<std::string>(row, "from"));
        e.to = detail::nodeId(map.graph, field<std::string>(row, "to"));
        e.lengthM = field<double>(row, "length_m");
        if (row.contains("speed_kmh")) e.speedKmh = field<double>(row, "speed_kmh");
        if (row.contains("capacity")) e.capacity = field<int>(row, "capacity");
        if (row.contains("traffic")) e.traffic = field<double>(row, "traffic");
        if (row.contains("blocked")) e.blocked = field<bool>(row, "blocked");
        const bool oneWay = row.contains("oneway") && field<bool>(row, "oneway");
        map.graph.addRoad(std::move(e), oneWay);
    });

    core::HashMap<std::uint32_t, bool> ids;
    detail::records(doc, "units", "unit", [&](const Json& row) {
        Vehicle v;
        v.id = field<std::uint32_t>(row, "id");
        if (!ids.insert(v.id, true)) throw std::runtime_error("duplicate unit id");
        v.callsign = field<std::string>(row, "callsign");
        if (v.callsign.empty()) throw std::runtime_error("callsign must be nonempty");
        v.atNode = detail::nodeId(map.graph, field<std::string>(row, "base"));
        map.units.push_back(std::move(v));
    });
    return map;
}
}
