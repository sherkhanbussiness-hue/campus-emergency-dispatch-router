#include "core/MinHeap.h"
#include <catch2/catch_test_macros.hpp>
#include <optional>
#include <random>
#include <tuple>
#include <vector>

using core::IndexedMinHeap;
using core::NodeId;

TEST_CASE("Heap breaks ties by heuristic, then node id", "[heap]") {
    IndexedMinHeap heap(5);
    REQUIRE(heap.empty());
    REQUIRE(heap.pushOrDecrease(3, 7, 5));
    REQUIRE(heap.pushOrDecrease(1, 7, 5));
    REQUIRE(heap.pushOrDecrease(4, 7, 3));
    REQUIRE(heap.pushOrDecrease(2, 9, 1));
    REQUIRE_FALSE(heap.pushOrDecrease(2, 10, 0));
    REQUIRE_FALSE(heap.pushOrDecrease(4, 7, 3));
    REQUIRE(heap.pushOrDecrease(3, 7, 2));
    REQUIRE(heap.pushOrDecrease(2, 6, 8));
    REQUIRE(heap.size() == 4);
    for (NodeId id : {2u, 3u, 4u, 1u}) {
        REQUIRE(heap.top().id == id);
        REQUIRE(heap.popMin().id == id);
        REQUIRE_FALSE(heap.contains(id));
    }
    REQUIRE(heap.empty());
    heap.pushOrDecrease(1, 5, 0);
    heap.pushOrDecrease(2, 4, 0);
    heap.clear();
    REQUIRE(heap.data().empty());
    REQUIRE_FALSE(heap.contains(1));
    REQUIRE_FALSE(heap.contains(2));
    REQUIRE(heap.pushOrDecrease(2, 99, 0));
    REQUIRE(heap.popMin().key == 99);
}

TEST_CASE("10,000 indexed heap operations agree with a linear scan", "[heap][random]") {
    using Entry = IndexedMinHeap::Entry;
    constexpr NodeId n = 97;
    IndexedMinHeap heap(n);
    std::vector<std::optional<Entry>> model(n);
    std::mt19937 rng(2026);
    const auto less = [](const Entry& a, const Entry& b) {
        return std::tie(a.key, a.tie, a.id) < std::tie(b.key, b.tie, b.id);
    };
    auto minimum = [&]() {
        std::optional<Entry> best;
        for (const auto& item : model)
            if (item && (!best || less(*item, *best))) best = item;
        return best;
    };
    std::size_t count = 0;
    for (int step = 0; step < 10000; ++step) {
        CAPTURE(step);
        if (count && rng() % 3 == 0) {
            const auto expected = minimum().value();
            const auto got = heap.popMin();
            REQUIRE(got.id == expected.id);
            REQUIRE(got.key == expected.key);
            REQUIRE(got.tie == expected.tie);
            REQUIRE_FALSE(heap.contains(got.id));
            model[got.id].reset();
            --count;
        } else {
            const NodeId id = rng() % n;
            const Entry e{id, double(rng() % 61), double(rng() % 9)};
            const bool improve = !model[id] || less(e, *model[id]);
            REQUIRE(heap.pushOrDecrease(id, e.key, e.tie) == improve);
            if (!model[id]) ++count;
            if (improve) model[id] = e;
            REQUIRE(heap.contains(id));
        }
        REQUIRE(heap.size() == count);
        REQUIRE(heap.empty() == (count == 0));
        if (count) REQUIRE(heap.top().id == minimum().value().id);
        const auto& data = heap.data();
        for (std::size_t i = 1; i < data.size(); ++i)
            if (less(data[i], data[(i-1)/2])) FAIL("A child precedes its parent");
    }
}
