// src/core/CircularQueue.h
#pragma once
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

namespace core {
template <class T>
class CircularQueue {                      // growable FIFO ring buffer
public:
    explicit CircularQueue(std::size_t cap = 8) : buf_(cap ? cap : 1) {}
    void push(T v) {
        if (size_ == buf_.size()) grow();
        buf_[(head_ + size_) % buf_.size()] = std::move(v);
        ++size_;
    }
    std::optional<T> pop() {
        if (size_ == 0) return std::nullopt;
        T v = std::move(buf_[head_]);
        head_ = (head_ + 1) % buf_.size();
        --size_;
        return v;
    }
    const T& at(std::size_t i) const { return buf_[(head_ + i) % buf_.size()]; }
    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
private:
    void grow() {
        std::vector<T> bigger(buf_.size() * 2);
        for (std::size_t i = 0; i < size_; ++i)
            bigger[i] = std::move(buf_[(head_ + i) % buf_.size()]);
        buf_ = std::move(bigger);
        head_ = 0;
    }
    std::vector<T> buf_;
    std::size_t head_ = 0, size_ = 0;
};
}
