#include "core/CircularQueue.h"
#include "core/Stack.h"
#include <catch2/catch_test_macros.hpp>
#include <deque>
#include <memory>
#include <string>

TEST_CASE("Queue grows while wrapped and preserves logical indexing", "[queue]") {
    core::CircularQueue<int> queue(4);
    REQUIRE(queue.empty());
    REQUIRE_FALSE(queue.pop().has_value());
    for (int i = 0; i < 4; ++i) queue.push(i);
    REQUIRE(queue.pop().value() == 0);
    REQUIRE(queue.pop().value() == 1);
    queue.push(4);
    queue.push(5);
    for (int i = 6; i < 130; ++i) queue.push(i);
    REQUIRE(queue.size() == 128);
    for (int i = 0; i < 128; ++i) REQUIRE(queue.at(i) == i + 2);
    for (int i = 2; i < 130; ++i) REQUIRE(queue.pop().value() == i);
    REQUIRE(queue.empty());
    REQUIRE_FALSE(queue.pop().has_value());
}

TEST_CASE("A zero-capacity queue survives repeated empty and refill cycles", "[queue]") {
    core::CircularQueue<int> q(0);
    std::deque<int> reference;
    for (int round = 0; round < 100; ++round) {
        for (int i = 0; i < 13; ++i) {
            q.push(round * 13 + i);
            reference.push_back(round * 13 + i);
        }
        const auto remove = round % 5 == 4 ? reference.size() : std::size_t(9);
        for (std::size_t i = 0; i < remove; ++i) {
            REQUIRE(q.pop().value() == reference.front());
            reference.pop_front();
        }
        REQUIRE(q.size() == reference.size());
    }
    REQUIRE(q.empty());
}

TEST_CASE("Stack pops LIFO and can be reused after clear", "[stack]") {
    core::Stack<std::string> stack;
    REQUIRE(stack.empty());
    REQUIRE_FALSE(stack.pop().has_value());
    stack.push("E20");
    stack.push("E25");
    REQUIRE(stack.size() == 2);
    REQUIRE(stack.pop().value() == "E25");
    REQUIRE(stack.pop().value() == "E20");
    stack.push("temporary");
    stack.clear();
    REQUIRE(stack.size() == 0);
    REQUIRE_FALSE(stack.pop().has_value());
    stack.push("new branch");
    REQUIRE(stack.pop().value() == "new branch");
}

TEST_CASE("Queue growth and stack pops transfer ownership", "[queue][stack]") {
    core::CircularQueue<std::unique_ptr<int>> q(1);
    core::Stack<std::unique_ptr<int>> stack;
    for (int i = 0; i < 32; ++i) q.push(std::make_unique<int>(i));
    while (auto item = q.pop()) stack.push(std::move(*item));
    for (int i = 31; i >= 0; --i) REQUIRE(*stack.pop().value() == i);
    REQUIRE(stack.empty());
}
