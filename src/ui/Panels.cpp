#include "Panels.h"
#include "Theme.h"
#include "sim/ScriptLoader.h"
#include <imgui_internal.h>
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <stdexcept>
#include <utility>

namespace ui {
namespace {
constexpr core::Heuristic modes[] = {
    core::Heuristic::Zero, core::Heuristic::Euclidean, core::Heuristic::Manhattan
};
const char* const names[] = {"Dijkstra", "A* Euclidean", "A* Manhattan"};
constexpr ImU32 accents[] = {kDijFrontier, kAStarFrontier, kManPath};
constexpr auto panelFlags = ImGuiWindowFlags_NoCollapse;

void section(const char* label) {
    ImGui::PushFont(heading);
    ImGui::PushStyleColor(ImGuiCol_Text, kDim);
    ImGui::SeparatorText(label);
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

void metric(const char* label, const char* fmt, ...) {
    ImGui::TextDisabled("%s", label);
    va_list args;
    va_start(args, fmt);
    char buf[128];
    std::vsnprintf(buf, sizeof buf, fmt, args);
    va_end(args);
    ImGui::PushFont(numbers);
    ImGui::SameLine();
    const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
    ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), right - ImGui::CalcTextSize(buf).x));
    ImGui::TextUnformatted(buf);
    ImGui::PopFont();
}

void nodePicker(const core::Graph& g, const char* id, core::NodeId& value) {
    if (value >= g.nodeCount()) return;
    const auto& n = g.node(value);
    const std::string preview = n.code + "  " + n.name;
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo(id, preview.c_str())) {
        for (core::NodeId i = 0; i < g.nodeCount(); ++i) {
            const auto& v = g.node(i);
            const auto label = v.code + "  " + v.name;
            if (ImGui::Selectable(label.c_str(), i == value)) value = i;
            if (i == value) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
}
}

void Trace::update(const core::Graph& g, double dt) {
    const bool changed = version_ != g.version() || source_ != from || target_ != to;
    if (changed || previous_ != algorithm) {
        if (changed || previous_ == -1) {
            for (int a = 0; a < 3; ++a) {
                std::array<double, 50> times{};
                for (auto& time : times) {
                    comparison[a] = core::findPath(g, from, to, modes[a], false);
                    time = comparison[a].elapsedMs;
                }
                std::sort(times.begin(), times.end());
                comparison[a].elapsedMs = (times[24] + times[25]) / 2.0;
            }
        }
        source_ = from;
        target_ = to;
        version_ = g.version();
        previous_ = algorithm;
        result = core::findPath(g, from, to, modes[algorithm], true);
        elapsed_ = 0;
        seek(g, playing ? 0 : last());
    }
    if (playing) {
        elapsed_ += dt;
        while (elapsed_ >= 0.20 && step < last()) {
            elapsed_ -= 0.20;
            seek(g, step + 1);
        }
        if (step == last()) playing = false;
    }
}

void Trace::seek(const core::Graph& g, int index) {
    step = std::clamp(index, 0, last());
    state.assign(g.nodeCount(), 0);
    heap.clear();
    if (result.trace.empty()) return;

    // A decrease is silent in the trace, so reproduce each relaxation in order.
    core::IndexedMinHeap open(g.nodeCount());
    std::vector<double> cost(g.nodeCount(), core::kInf);
    int event = 0;
    const auto h = modes[algorithm];
    const auto initial = core::estimate(g, from, to, h);
    cost[from] = 0;
    open.pushOrDecrease(from, initial, initial);
    state[from] = 1;
    while (event < step && !open.empty()) {
        const auto u = open.popMin().id;
        state[u] = 2;
        if (++event == step || u == to) break;
        for (const auto id : g.outEdges(u)) {
            const auto v = g.edge(id).to;
            const auto next = cost[u] + g.travelTime(id);
            if (state[v] == 2 || next >= cost[v]) continue;
            cost[v] = next;
            const double tie = core::estimate(g, v, to, h);
            const bool discover = !open.contains(v);
            open.pushOrDecrease(v, next + tie, tie);
            if (discover) {
                state[v] = 1;
                if (++event == step) break;
            }
        }
    }
    heap = open.data();
}

void Panels::init(sim::Simulation& sim, const std::filesystem::path& data) {
    std::snprintf(mapPath_, sizeof mapPath_, "%s", (data / "campus.json").u8string().c_str());
    std::snprintf(scriptPath_, sizeof scriptPath_, "%s", (data / "demo_events.json").u8string().c_str());
    load(sim, false);
}

void Panels::load(sim::Simulation& sim, bool script) {
    try {
        sim::Simulation fresh;
        if (script) {
            if (base_.graph.nodeCount() == 0) throw std::runtime_error("Load a map first.");
            auto events = sim::ScriptLoader::load(std::filesystem::u8path(scriptPath_), base_.graph);
            fresh.load(base_.graph, base_.units);
            fresh.setScript(std::move(events));
            fresh.step(0);
        } else {
            auto map = sim::MapLoader::load(std::filesystem::u8path(mapPath_));
            fresh.load(map.graph, map.units);
            base_ = std::move(map);
        }
        sim = std::move(fresh);
        canvas_ = MapCanvas{};
        trace_ = Trace{};
        const auto& g = sim.graph();
        if (g.nodeCount()) {
            trace_.from = g.findNode("N16").value_or(0);
            trace_.to = g.findNode("N10").value_or(core::NodeId(g.nodeCount() - 1));
            canvas_.node = trace_.from;
        }
        canvas_.showSearch = !script;
        paused = !script;
        logged_ = 0;
        query_[0] = 0;
        searchError_.clear();
        error_.clear();
    } catch (const std::exception& e) {
        error_ = std::string(script ? "Script not loaded: " : "Map not loaded: ") + e.what();
    }
}

void Panels::dock() {
    const auto id = ImHashStr("DispatchDockspace");
    const auto* viewport = ImGui::GetMainViewport();
    if (!layoutChecked_ && !ImGui::DockBuilderGetNode(id)) {
        ImGui::DockBuilderAddNode(id, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(id, viewport->WorkSize);
        ImGuiID mid = id, left, right, bottom, trace;
        ImGui::DockBuilderSplitNode(mid, ImGuiDir_Left, .19f, &left, &mid);
        ImGui::DockBuilderSplitNode(mid, ImGuiDir_Right, .22f / .81f, &right, &mid);
        ImGui::DockBuilderSplitNode(mid, ImGuiDir_Down, .23f, &bottom, &mid);
        ImGui::DockBuilderSplitNode(bottom, ImGuiDir_Right, .43f, &trace, &bottom);
        ImGui::DockBuilderDockWindow("Operations", left);
        ImGui::DockBuilderDockWindow("Map", mid);
        ImGui::DockBuilderDockWindow("Analytics", right);
        ImGui::DockBuilderDockWindow("Event log", bottom);
        ImGui::DockBuilderDockWindow("Trace", trace);
        ImGui::DockBuilderFinish(id);
    }
    layoutChecked_ = true;
    ImGui::DockSpaceOverViewport(id, viewport, ImGuiDockNodeFlags_AutoHideTabBar);
}

void Panels::toolbar(sim::Simulation& sim) {
    const auto& io = ImGui::GetIO();
    if (!io.WantTextInput && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
        if (ImGui::IsKeyPressed(ImGuiKey_Space, false)) paused = !paused;
        if (ImGui::IsKeyPressed(ImGuiKey_F, false)) canvas_.fit = true;
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z, false)) sim.post(sim::Undo{});
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y, false)) sim.post(sim::Redo{});
    }

    if (!ImGui::BeginMainMenuBar()) return;
    const float width = io.DisplaySize.x / scale;
    if (width >= 1150) {
        ImGui::PushFont(heading);
        ImGui::TextColored(color(kPath), "CAMPUS DISPATCH");
        ImGui::PopFont();
        ImGui::Separator();
    }
    if (ImGui::Button("Load")) ImGui::OpenPopup("Load map");
    if (ImGui::Button("Script")) ImGui::OpenPopup("Run script");
    for (int i = 0; i < 2; ++i) {
        if (ImGui::BeginPopup(i ? "Run script" : "Load map")) {
            ImGui::TextUnformatted(i ? "Script file" : "Campus map");
            ImGui::SetNextItemWidth(std::min(520.0f * scale, io.DisplaySize.x * 0.75f));
            const bool enter = ImGui::InputText("##file", i ? scriptPath_ : mapPath_,
                                               sizeof mapPath_, ImGuiInputTextFlags_EnterReturnsTrue);
            if (i) ImGui::TextDisabled("Restarts the loaded map at 0 s.");
            if (ImGui::Button(i ? "Run script" : "Load map") || enter) {
                load(sim, i != 0);
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }
    ImGui::Separator();
    if (ImGui::Button(paused ? "Resume" : "Pause", {80 * scale, 0})) paused = !paused;
    ImGui::SetNextItemWidth(92 * scale);
    ImGui::SliderInt("##speed", &speed, 1, 20, "%dx", ImGuiSliderFlags_AlwaysClamp);
    ImGui::PushFont(numbers);
    ImGui::TextColored(color(paused ? kDim : kPath), "%.1f s", sim.timeS());
    ImGui::PopFont();
    ImGui::Separator();
    auto history = [&](bool undo, std::size_t depth) {
        std::string label = undo ? "Undo (" : "Redo (";
        label += std::to_string(depth) + ")";
        ImGui::BeginDisabled(depth == 0);
        if (ImGui::Button(label.c_str())) {
            if (undo) sim.post(sim::Undo{});
            else sim.post(sim::Redo{});
        }
        ImGui::EndDisabled();
    };
    history(true, sim.history().undoDepth());
    history(false, sim.history().redoDepth());
    if (width >= 850) {
        ImGui::Separator();
        ImGui::SetNextItemWidth(167 * scale);
        if (ImGui::Combo("##algorithm", &trace_.algorithm, names, 3)) canvas_.showSearch = true;
    }
    ImGui::EndMainMenuBar();
}

void Panels::controls(sim::Simulation& sim) {
    if (!ImGui::Begin("Operations", nullptr, panelFlags)) { ImGui::End(); return; }
    const auto& g = sim.graph();
    section("CONTROLS");
    ImGui::SetNextItemWidth(-59 * scale);
    bool go = ImGui::InputTextWithHint("##node", "Node ID or name", query_, sizeof query_,
                                       ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if (ImGui::Button("Find", {-1, 0}) || go) {
        if (auto n = g.findNode(query_)) {
            canvas_.node = canvas_.focus = *n;
            canvas_.edge = core::kNoEdge;
            searchError_.clear();
        } else searchError_ = "No matching landmark";
    }
    if (!searchError_.empty()) ImGui::TextColored(color(kCongested), "%s", searchError_.c_str());
    int tool = static_cast<int>(canvas_.tool);
    ImGui::SetNextItemWidth(-1);
    if (ImGui::Combo("##tool", &tool, "Place incident\0Inspect\0Set start\0Set destination\0Set traffic\0"))
        canvas_.tool = static_cast<MapCanvas::Tool>(tool);
    if (canvas_.tool == MapCanvas::Tool::Incident) {
        ImGui::SetNextItemWidth(-1);
        int severity = canvas_.severity - 1;
        if (ImGui::Combo("##severity", &severity, "Severity  1\0Severity  2\0Severity  3\0"))
            canvas_.severity = severity + 1;
        ImGui::SetNextItemWidth(-1);
        ImGui::SliderFloat("##service", &canvas_.serviceS, 1, 120, "Service  %.0f s", ImGuiSliderFlags_AlwaysClamp);
    }
    ImGui::SetNextItemWidth(-1);
    ImGui::SliderFloat("##traffic", &canvas_.traffic, 1, 5, "Traffic  %.1fx", ImGuiSliderFlags_AlwaysClamp);
    ImGui::TextDisabled("Right-click to block a road");
    ImGui::TextDisabled("Shift + right-click for traffic");

    section("ROUTE");
    if (ImGui::GetIO().DisplaySize.x < 850 * scale) {
        ImGui::SetNextItemWidth(-1);
        if (ImGui::Combo("##algorithm", &trace_.algorithm, names, 3)) canvas_.showSearch = true;
    }
    const auto oldFrom = trace_.from, oldTo = trace_.to;
    nodePicker(g, "##from", trace_.from);
    ImGui::SetItemTooltip("Start");
    nodePicker(g, "##to", trace_.to);
    ImGui::SetItemTooltip("Destination");
    if (oldFrom != trace_.from || oldTo != trace_.to) canvas_.showSearch = true;
    ImGui::Checkbox("Show search", &canvas_.showSearch);
    ImGui::SameLine();
    if (ImGui::Button("Fit (F)", {-1, 0})) canvas_.fit = true;

    section("UNITS");
    std::vector<std::uint32_t> ids;
    sim.units().forEach([&](auto id, const auto&) { ids.push_back(id); });
    std::sort(ids.begin(), ids.end());
    if (ids.empty()) ImGui::TextDisabled("No units");
    for (auto id : ids) {
        const auto& v = *sim.units().find(id);
        const bool waiting = v.status == sim::UnitStatus::Holding;
        const char* status = v.retreating ? "Retreating" : waiting ? "Holding" :
            v.status == sim::UnitStatus::EnRoute ? "En route" :
            v.status == sim::UnitStatus::OnScene ? "On scene" : "Idle";
        ImGui::TextUnformatted(v.callsign.c_str());
        ImGui::SameLine();
        ImGui::TextColored(color(v.retreating || waiting ? kCongested :
                            v.incidentId ? kPath : kDim), "%s", status);
        if (v.incidentId) {
            const auto& i = *sim.incidents().find(v.incidentId);
            ImGui::TextWrapped("#%u  %s", i.id, g.node(i.node).name.c_str());
            if (waiting) ImGui::TextColored(color(kBlocked), "No route");
            else if (v.status == sim::UnitStatus::OnScene) metric("Service", "%.1f s", v.serviceLeftS);
            else metric("ETA", "%.1f s", v.etaS);
        } else if (v.atNode < g.nodeCount())
            ImGui::TextDisabled("%s", g.node(v.atNode).name.c_str());
    }
    section("PENDING DISPATCH");
    const auto& q = sim.pending();
    if (q.empty()) ImGui::TextDisabled("No waiting tickets");
    else metric("Queue length", "%zu", q.size());
    for (std::size_t j = 0; j < q.size(); ++j) {
        const auto& i = *sim.incidents().find(q.at(j));
        ImGui::TextWrapped("%zu. #%u  %s", j + 1, i.id, g.node(i.node).name.c_str());
        ImGui::TextDisabled("Severity %d   %.1f s waiting", i.severity, sim.timeS() - i.createdAtS);
    }
    ImGui::End();
}

void Panels::analytics(sim::Simulation& sim) {
    if (!ImGui::Begin("Analytics", nullptr, panelFlags)) { ImGui::End(); return; }
    const auto& g = sim.graph();
    const auto& r = trace_.comparison[trace_.algorithm];
    section("TELEMETRY");
    ImGui::TextColored(color(accents[trace_.algorithm]), "%s", names[trace_.algorithm]);
    if (trace_.from < g.nodeCount() && trace_.to < g.nodeCount()) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s > %s", g.node(trace_.from).code.c_str(), g.node(trace_.to).code.c_str());
    }
    if (r.found) {
        metric("Path cost", "%.1f s", r.costS);
        metric("Distance", "%.0f m", r.lengthM);
    } else ImGui::TextColored(color(kBlocked), "No route");
    metric("Nodes expanded", "%zu", r.nodesExpanded);
    metric("Edges relaxed", "%zu", r.edgesRelaxed);
    metric("Runtime", "%.5f ms", r.elapsedMs);
    metric("Heap now / peak", "%zu / %zu", trace_.heap.size(), r.peakHeap);

    section("COMPARE");
    const bool narrow = ImGui::GetContentRegionAvail().x < 255 * scale;
    if (ImGui::BeginTable("##compare", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableSetupColumn("Metric", ImGuiTableColumnFlags_WidthStretch, 1.1f);
        for (const char* name : names) ImGui::TableSetupColumn(name);
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
        ImGui::TableNextColumn();
        ImGui::TextDisabled("Mode");
        for (int a = 0; a < 3; ++a) {
            ImGui::TableNextColumn();
            ImGui::PushStyleColor(ImGuiCol_Text, accents[a]);
            if (ImGui::Selectable(a == 0 ? "Dij" : a == 1 ? "Eucl" : "Man", trace_.algorithm == a)) {
                trace_.algorithm = a;
                trace_.update(g, 0);
                canvas_.showSearch = true;
            }
            ImGui::PopStyleColor();
            ImGui::SetItemTooltip("%s", names[a]);
        }
        const char* labels[] = {"Cost s", "Nodes", "Peak", "ms"};
        for (int row = 0; row < 4; ++row) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", labels[row]);
            ImGui::PushFont(numbers);
            for (const auto& value : trace_.comparison) {
                ImGui::TableNextColumn();
                if (row == 0 && !value.found) ImGui::TextUnformatted("--");
                else if (row == 0) ImGui::Text("%.1f", value.costS);
                else if (row == 1) ImGui::Text("%zu", value.nodesExpanded);
                else if (row == 2) ImGui::Text("%zu", value.peakHeap);
                else ImGui::Text("%.*f", narrow ? 3 : 4, value.elapsedMs);
            }
            ImGui::PopFont();
        }
        ImGui::EndTable();
    }
    ImGui::TextDisabled("Median of 50 runs, trace off");
    ImGui::TextColored(color(kManPath), "Manhattan can overestimate.");

    section("INSPECTOR");
    if (canvas_.edge < g.edgeCount()) {
        const auto id = canvas_.edge;
        const auto& e = g.edge(id);
        ImGui::TextWrapped("%s  %s", e.code.c_str(), e.name.c_str());
        ImGui::TextDisabled("%s %s %s", g.node(e.from).code.c_str(),
                            e.twin == core::kNoEdge ? "->" : "<->", g.node(e.to).code.c_str());
        metric("Length / limit", "%.0f m / %.0f km/h", e.lengthM, e.speedKmh);
        metric("Capacity", "%d veh/h", e.capacity);
        metric("Traffic", "%.1fx", e.traffic);
        if (e.blocked) ImGui::TextColored(color(kBlocked), "Blocked");
        else metric("Travel time", "%.1f s", g.travelTime(id));
        if (ImGui::Button(e.blocked ? "Open" : "Block"))
            sim.post(sim::SetRoad{id, {e.traffic, !e.blocked}});
        ImGui::SameLine();
        if (ImGui::Button("Set traffic")) sim.post(sim::SetRoad{id, {canvas_.traffic, e.blocked}});
        ImGui::SameLine();
        if (ImGui::Button("Clear")) sim.post(sim::SetRoad{id, sim.initialState(id)});
    } else if (canvas_.node < g.nodeCount()) {
        const auto id = canvas_.node;
        const auto& n = g.node(id);
        ImGui::TextWrapped("%s  %s", n.code.c_str(), n.name.c_str());
        ImGui::TextDisabled("%s   (%.0f, %.0f) m", n.type.c_str(), n.pos.x, n.pos.y);
        metric("Outgoing edges", "%zu", g.outEdges(id).size());
        if (ImGui::Button("Use as start")) { trace_.from = id; canvas_.showSearch = true; }
        ImGui::SameLine();
        if (ImGui::Button("Use as goal")) { trace_.to = id; canvas_.showSearch = true; }
    } else ImGui::TextDisabled("Select a road or node.");
    metric("Graph version", "%llu", static_cast<unsigned long long>(g.version()));
    if (ImGui::CollapsingHeader("Hash maps", ImGuiTreeNodeFlags_DefaultOpen)) {
        metric("Units load / probe", "%.1f%% / %zu", sim.units().loadFactor()*100, sim.units().longestProbe());
        metric("Tickets load / probe", "%.1f%% / %zu", sim.incidents().loadFactor()*100, sim.incidents().longestProbe());
    }
    if (ImGui::CollapsingHeader("Indexed min-heap", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::BeginTable("##heap", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchSame)) {
            for (const char* title : {"Slot", "Node", "f", "h"}) ImGui::TableSetupColumn(title);
            ImGui::TableHeadersRow();
            ImGui::PushFont(numbers);
            for (std::size_t i = 0; i < trace_.heap.size(); ++i) {
                const auto& entry = trace_.heap[i];
                ImGui::TableNextRow();
                ImGui::TableNextColumn(); ImGui::Text("%zu", i);
                ImGui::TableNextColumn(); ImGui::TextUnformatted(g.node(entry.id).code.c_str());
                ImGui::TableNextColumn(); ImGui::Text("%.1f", entry.key);
                ImGui::TableNextColumn(); ImGui::Text("%.1f", entry.tie);
            }
            ImGui::PopFont();
            ImGui::EndTable();
        }
    }
    ImGui::End();
}

void Panels::playback(const core::Graph& graph) {
    if (!ImGui::Begin("Trace", nullptr, panelFlags)) { ImGui::End(); return; }
    section("TRACE");
    auto& t = trace_;
    ImGui::BeginDisabled(t.result.trace.empty());
    if (ImGui::Button(t.playing ? "Pause" : "Play")) {
        if (!t.playing && t.step == t.last()) t.seek(graph, 0);
        t.playing = !t.playing;
        canvas_.showSearch = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Step")) {
        t.playing = false;
        t.seek(graph, t.step == t.last() ? 0 : t.step + 1);
        canvas_.showSearch = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset")) {
        t.playing = false;
        t.seek(graph, 0);
        canvas_.showSearch = true;
    }
    int step = t.step;
    ImGui::SetNextItemWidth(-1);
    if (ImGui::SliderInt("##step", &step, 0, t.last(), "Event %d", ImGuiSliderFlags_AlwaysClamp)) {
        t.playing = false;
        t.seek(graph, step);
        canvas_.showSearch = true;
    }
    if (!t.result.trace.empty()) {
        const auto& event = t.result.trace[t.step];
        const bool expand = event.type == core::TraceEvent::Type::Expand;
        ImGui::TextColored(color(accents[t.algorithm]), "%s  %s", expand ? "Expand" : "Discover",
                           graph.node(event.node).code.c_str());
        ImGui::SameLine();
        ImGui::TextDisabled("Heap %u   %d/%d", event.heapSize, t.step, t.last());
    }
    ImGui::EndDisabled();
    ImGui::End();
}

void Panels::log(const sim::Simulation& sim) {
    if (!ImGui::Begin("Event log", nullptr, panelFlags)) { ImGui::End(); return; }
    section("EVENT LOG");
    ImGui::BeginChild("##entries", ImVec2(0,0), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
    if (!error_.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, kBlocked);
        ImGui::TextWrapped("%s", error_.c_str());
        ImGui::PopStyleColor();
        if (ImGui::SmallButton("Dismiss")) error_.clear();
    }
    const auto& log = sim.log();
    if (log.empty()) {
        ImGui::TextWrapped("%s", base_.name.c_str());
        ImGui::TextDisabled("%zu nodes    %zu directed edges", sim.graph().nodeCount(), sim.graph().edgeCount());
        ImGui::TextWrapped("Click a node to send a unit, or run the demo from Script.");
    }
    for (const auto& e : log) {
        ImGui::PushFont(numbers);
        ImGui::TextColored(color(kAStarFrontier), "%6.1f", e.timeS);
        ImGui::PopFont();
        ImGui::SameLine();
        ImGui::TextWrapped("%s", e.message.c_str());
    }
    if (!error_.empty()) ImGui::SetScrollY(0);
    else if (logged_ != log.size()) ImGui::SetScrollHereY(1.0f);
    logged_ = log.size();
    ImGui::EndChild();
    ImGui::End();
}

void Panels::draw(sim::Simulation& sim, double frame) {
    toolbar(sim);
    dock();
    controls(sim);
    trace_.update(sim.graph(), frame);
    analytics(sim);
    trace_.update(sim.graph(), 0);
    playback(sim.graph());
    canvas_.draw(sim, trace_, base_.name);
    log(sim);
    sim.setHeuristic(modes[trace_.algorithm]);
}
}
