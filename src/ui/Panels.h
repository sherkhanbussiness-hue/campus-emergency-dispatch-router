#pragma once
#include "MapCanvas.h"
#include "core/MinHeap.h"
#include "sim/MapLoader.h"
#include <array>
#include <filesystem>
#include <string>

namespace ui {
struct Trace {
    core::NodeId from = core::kNoNode, to = core::kNoNode;
    int algorithm = 1;
    std::array<core::SearchResult, 3> comparison{};
    core::SearchResult result;
    int step = 0;
    bool playing = false;
    std::vector<unsigned char> state;  // 0 unseen, 1 frontier, 2 visited
    std::vector<core::IndexedMinHeap::Entry> heap;

    int last() const { return result.trace.empty() ? 0 : int(result.trace.size()) - 1; }
    void update(const core::Graph& g, double dt);
    void seek(const core::Graph& g, int index);
private:
    int previous_ = -1;
    core::NodeId source_ = core::kNoNode, target_ = core::kNoNode;
    std::uint64_t version_ = 0;
    double elapsed_ = 0;
};

class Panels {
public:
    bool paused = true;
    int speed = 1;
    void init(sim::Simulation& sim, const std::filesystem::path& data);
    void draw(sim::Simulation& sim, double frame);
    void requestFit() { canvas_.fit = true; }
private:
    MapCanvas canvas_;
    Trace trace_;
    sim::MapData base_;
    char mapPath_[1024]{}, scriptPath_[1024]{}, query_[128]{};
    std::string error_, searchError_;
    std::size_t logged_ = 0;
    bool layoutChecked_ = false;
    void load(sim::Simulation& sim, bool script);
    void toolbar(sim::Simulation& sim);
    void dock();
    void controls(sim::Simulation& sim);
    void analytics(sim::Simulation& sim);
    void playback(const core::Graph& graph);
    void log(const sim::Simulation& sim);
};
}
