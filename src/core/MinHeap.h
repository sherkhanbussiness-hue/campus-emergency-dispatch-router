// src/core/MinHeap.h
#pragma once
#include "Types.h"
#include <cassert>
#include <cstddef>
#include <utility>
#include <vector>

namespace core {

class IndexedMinHeap {
public:
    struct Entry { NodeId id; double key; double tie; };

    explicit IndexedMinHeap(std::size_t idCount) : pos_(idCount, npos) {}

    bool empty() const { return heap_.empty(); }
    std::size_t size() const { return heap_.size(); }
    bool contains(NodeId id) const { return pos_[id] != npos; }
    const Entry& top() const { assert(!empty()); return heap_.front(); }

    // Insert a new id, or lower the key of an existing one.
    // Returns false if the id is present with an equal or better key.
    bool pushOrDecrease(NodeId id, double key, double tie) {
        const Entry e{id, key, tie};
        if (!contains(id)) {
            pos_[id] = heap_.size();
            heap_.push_back(e);
        } else if (less(e, heap_[pos_[id]])) {
            heap_[pos_[id]] = e;
        } else {
            return false;
        }
        siftUp(pos_[id]);
        return true;
    }

    Entry popMin() {
        assert(!empty());
        const Entry out = heap_.front();
        swapAt(0, heap_.size() - 1);
        heap_.pop_back();
        pos_[out.id] = npos;
        if (!empty()) siftDown(0);
        return out;
    }

    void clear() {
        for (const Entry& e : heap_) pos_[e.id] = npos;
        heap_.clear();
    }

    const std::vector<Entry>& data() const { return heap_; }   // heap viewer

private:
    static constexpr std::size_t npos = static_cast<std::size_t>(-1);

    static bool less(const Entry& a, const Entry& b) {
        if (a.key != b.key) return a.key < b.key;
        if (a.tie != b.tie) return a.tie < b.tie;
        return a.id < b.id;
    }
    void swapAt(std::size_t a, std::size_t b) {
        std::swap(heap_[a], heap_[b]);
        pos_[heap_[a].id] = a;
        pos_[heap_[b].id] = b;
    }
    void siftUp(std::size_t i) {
        while (i > 0) {
            const std::size_t p = (i - 1) / 2;
            if (!less(heap_[i], heap_[p])) break;
            swapAt(i, p);
            i = p;
        }
    }
    void siftDown(std::size_t i) {
        for (;;) {
            std::size_t best = i;
            const std::size_t l = 2 * i + 1, r = l + 1;
            if (l < heap_.size() && less(heap_[l], heap_[best])) best = l;
            if (r < heap_.size() && less(heap_[r], heap_[best])) best = r;
            if (best == i) return;
            swapAt(i, best);
            i = best;
        }
    }

    std::vector<Entry> heap_;
    std::vector<std::size_t> pos_;
};
}
