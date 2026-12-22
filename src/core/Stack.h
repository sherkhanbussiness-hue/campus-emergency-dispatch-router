// src/core/Stack.h
#pragma once
#include <optional>
#include <utility>
#include <vector>

namespace core {
template <class T>
class Stack {                              // array-backed LIFO
public:
    void push(T v) { data_.push_back(std::move(v)); }
    std::optional<T> pop() {
        if (data_.empty()) return std::nullopt;
        T v = std::move(data_.back());
        data_.pop_back();
        return v;
    }
    bool empty() const { return data_.empty(); }
    std::size_t size() const { return data_.size(); }
    void clear() { data_.clear(); }
private:
    std::vector<T> data_;
};
}
