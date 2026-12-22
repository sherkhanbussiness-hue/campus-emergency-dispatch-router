#include "sim/MapLoader.h"
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
void usage(std::ostream& out) {
    out << "dispatch_cli [--map FILE] --from NODE --to NODE "
           "[--compare | --algorithm dijkstra|euclidean|manhattan]\n"
           "NODE is a node ID or a quoted landmark name.\n";
}

bool report(const core::Graph& g, core::NodeId from, core::NodeId to,
            core::Heuristic h, const char* name) {
    const auto result = core::findPath(g, from, to, h, false);
    std::cout << name << '\n' << std::fixed << std::setprecision(1);
    if (result.found) {
        std::cout << "  Cost " << result.costS << " s   Length " << result.lengthM << " m\n  ";
        for (std::size_t i = 0; i < result.nodes.size(); ++i)
            std::cout << (i ? " -> " : "") << g.node(result.nodes[i]).code;
        std::cout << '\n';
    } else {
        std::cout << "  No route\n";
    }
    std::cout << "  Expanded " << result.nodesExpanded << "   Relaxed " << result.edgesRelaxed
              << "   Peak heap " << result.peakHeap << "   Runtime "
              << std::setprecision(6) << result.elapsedMs << " ms\n";
    return result.found;
}
}

int main(int argc, char** argv) {
    try {
        auto path = std::filesystem::absolute(argv[0]).parent_path() / "data" / "campus.json";
        std::string from, to, algorithm;
        bool compare = false;
        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--help" || arg == "-h") { usage(std::cout); return 0; }
            if (arg == "--compare") { compare = true; continue; }
            if (arg != "--from" && arg != "--to" && arg != "--map" && arg != "--algorithm")
                throw std::invalid_argument("Unknown option " + arg);
            if (++i == argc) throw std::invalid_argument("Missing value for " + arg);
            if (arg == "--map") path = argv[i];
            else if (arg == "--from") from = argv[i];
            else if (arg == "--to") to = argv[i];
            else algorithm = argv[i];
        }
        if (from.empty() || to.empty() || (compare && !algorithm.empty())) {
            usage(std::cerr);
            return 2;
        }
        if (algorithm.empty()) algorithm = "euclidean";
        if (algorithm != "dijkstra" && algorithm != "euclidean" && algorithm != "manhattan")
            throw std::invalid_argument("Unknown algorithm " + algorithm);

        const auto map = sim::MapLoader::load(path);
        const auto& g = map.graph;
        const auto src = g.findNode(from), dst = g.findNode(to);
        if (!src || !dst) throw std::invalid_argument("Unknown node " + (!src ? from : to));
        std::cout << map.name << "   " << g.node(*src).name << " -> " << g.node(*dst).name << "\n";
        bool found = true;
        if (compare || algorithm == "dijkstra")
            found &= report(g, *src, *dst, core::Heuristic::Zero, "Dijkstra");
        if (compare || algorithm == "euclidean")
            found &= report(g, *src, *dst, core::Heuristic::Euclidean, "A* Euclidean");
        if (compare || algorithm == "manhattan")
            found &= report(g, *src, *dst, core::Heuristic::Manhattan, "A* Manhattan (may be suboptimal)");
        return found ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << "dispatch_cli: " << e.what() << '\n';
        return 2;
    }
}
