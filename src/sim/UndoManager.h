// src/sim/UndoManager.h
#pragma once
#include "core/Graph.h"
#include "core/Stack.h"

namespace sim {
struct RoadEdit { core::EdgeId edge; core::EdgeState before, after; };

class UndoManager {
public:
    void apply(core::Graph& g, core::EdgeId e, core::EdgeState after) {
        const RoadEdit edit{e, g.roadState(e), after};
        g.setRoadState(e, after);
        undo_.push(edit);
        redo_.clear();                    // a new edit ends the redo branch
    }
    bool undo(core::Graph& g) {
        auto e = undo_.pop();
        if (!e) return false;
        g.setRoadState(e->edge, e->before);
        redo_.push(*e);
        return true;
    }
    bool redo(core::Graph& g) {
        auto e = redo_.pop();
        if (!e) return false;
        g.setRoadState(e->edge, e->after);
        undo_.push(*e);
        return true;
    }
    std::size_t undoDepth() const { return undo_.size(); }
    std::size_t redoDepth() const { return redo_.size(); }
private:
    core::Stack<RoadEdit> undo_, redo_;
};
}
