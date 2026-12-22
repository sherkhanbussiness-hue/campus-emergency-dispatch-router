#include "core/HashMap.h"
#include <catch2/catch_test_macros.hpp>
#include <random>
#include <string>
#include <unordered_map>

namespace {
struct Collide {
    std::size_t operator()(std::uint32_t) const { return 15; }
};

template<class Hash>
void compareMap(std::uint32_t range) {
    core::HashMap<std::uint32_t, int, Hash> actual;
    std::unordered_map<std::uint32_t, int> expected;
    std::mt19937 rng(42);
    for (int step = 0; step < 100000; ++step) {
        const std::uint32_t key = rng() % range;
        const int value = int(rng() % 1000000);
        CAPTURE(step, key);
        switch (rng() % 4) {
        case 0: {
            const auto inserted = expected.emplace(key, value).second;
            REQUIRE(actual.insert(key, value) == inserted);
            break;
        }
        case 1:
            expected[key] = value;
            actual.insertOrAssign(key, value);
            break;
        case 2:
            REQUIRE(actual.erase(key) == (expected.erase(key) != 0));
            break;
        default:
            REQUIRE(actual.contains(key) == (expected.count(key) == 1));
        }

        const auto it = expected.find(key);
        const auto* found = actual.find(key);
        REQUIRE((found != nullptr) == (it != expected.end()));
        if (found) REQUIRE(*found == it->second);
        REQUIRE(actual.size() == expected.size());
        REQUIRE(actual.loadFactor() <= 0.70);
        REQUIRE((actual.capacity() & (actual.capacity() - 1)) == 0);
    }

    const auto& snapshot = actual;
    snapshot.forEach([&](auto key, int value) {
        REQUIRE(expected.at(key) == value);
        REQUIRE(expected.erase(key) == 1);
    });
    REQUIRE(expected.empty());
}
}

TEST_CASE("Hash map agrees with a reference over 100,000 operations", "[hashmap][random]") {
    compareMap<core::Hash<std::uint32_t>>(4096);
}

TEST_CASE("100,000 operations with a single shared hash", "[hashmap][random]") {
    compareMap<Collide>(127);
}

TEST_CASE("Tombstones preserve wrapped chains and cannot mask duplicates", "[hashmap]") {
    core::HashMap<std::uint32_t, int, Collide> map;
    REQUIRE(map.longestProbe() == 0);
    for (unsigned i = 0; i < 11; ++i) REQUIRE(map.insert(i, int(i)));
    REQUIRE(map.capacity() == 16);
    REQUIRE(map.longestProbe() == 11);
    for (unsigned i = 0; i < 8; ++i) REQUIRE(map.erase(i));
    REQUIRE_FALSE(map.erase(0));
    REQUIRE_FALSE(map.insert(10, 123));
    REQUIRE(*map.find(10) == 10);
    REQUIRE(map.insert(12, 42));
    REQUIRE(map.capacity() == 16);
    REQUIRE(map.longestProbe() == 4);
    for (unsigned i = 13; i <= 20; ++i) REQUIRE(map.insert(i, int(i)));
    REQUIRE(map.capacity() == 32);
    REQUIRE(*map.find(12) == 42);
}

TEST_CASE("String keys support overwrite, mutable traversal and independent copies", "[hashmap]") {
    core::HashMap<std::string, int> nodes;
    REQUIRE(nodes.insert("Medical Center", 6));
    REQUIRE(nodes.insert("N07", 6));
    REQUIRE_FALSE(nodes.insert("N07", 100));
    nodes.insertOrAssign("N07", 7);
    auto copy = nodes;
    copy.forEach([](const auto&, int& value) { ++value; });
    REQUIRE(*nodes.find("N07") == 7);
    REQUIRE(*copy.find("N07") == 8);
    REQUIRE(*copy.find("Medical Center") == 7);
    REQUIRE(copy.find("unknown") == nullptr);
}
