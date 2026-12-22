// src/core/HashMap.h
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace core {

template <class K> struct Hash;

template <> struct Hash<std::uint32_t> {   // splitmix64 finaliser
    std::size_t operator()(std::uint32_t v) const {
        std::uint64_t x = v + 0x9e3779b97f4a7c15ULL;
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
        return static_cast<std::size_t>(x ^ (x >> 31));
    }
};

template <> struct Hash<std::string> {     // FNV-1a
    std::size_t operator()(const std::string& s) const {
        std::uint64_t h = 14695981039346656037ULL;
        for (unsigned char c : s) { h ^= c; h *= 1099511628211ULL; }
        return static_cast<std::size_t>(h);
    }
};

template <class K, class V, class H = Hash<K>>
class HashMap {
    enum class State : std::uint8_t { Empty, Full, Deleted };
    struct Slot { State state = State::Empty; K key{}; V value{}; };

public:
    HashMap() : slots_(16) {}

    // Returns false (and changes nothing) if the key already exists.
    bool insert(const K& key, V value) {
        if (find(key)) return false;
        place(key, std::move(value));
        return true;
    }
    void insertOrAssign(const K& key, V value) {
        if (V* v = find(key)) *v = std::move(value);
        else place(key, std::move(value));
    }
    V* find(const K& key) {
        const std::size_t i = indexOf(key);
        return i == npos ? nullptr : &slots_[i].value;
    }
    const V* find(const K& key) const {
        const std::size_t i = indexOf(key);
        return i == npos ? nullptr : &slots_[i].value;
    }
    bool contains(const K& key) const { return indexOf(key) != npos; }
    bool erase(const K& key) {
        const std::size_t i = indexOf(key);
        if (i == npos) return false;
        slots_[i] = Slot{};
        slots_[i].state = State::Deleted;
        --size_; ++tombstones_;
        return true;
    }
    template <class F> void forEach(F&& f) {
        for (auto& s : slots_) if (s.state == State::Full) f(s.key, s.value);
    }
    template <class F> void forEach(F&& f) const {
        for (const auto& s : slots_) if (s.state == State::Full) f(s.key, s.value);
    }
    std::size_t size() const { return size_; }
    std::size_t capacity() const { return slots_.size(); }
    double loadFactor() const { return double(size_) / double(slots_.size()); }
    std::size_t longestProbe() const {     // shown in the Inspector
        std::size_t worst = 0, mask = slots_.size() - 1;
        for (std::size_t i = 0; i < slots_.size(); ++i)
            if (slots_[i].state == State::Full) {
                const std::size_t home = H{}(slots_[i].key) & mask;
                worst = std::max(worst, ((i - home) & mask) + 1);
            }
        return worst;
    }

private:
    static constexpr std::size_t npos = static_cast<std::size_t>(-1);

    std::size_t indexOf(const K& key) const {
        const std::size_t mask = slots_.size() - 1;
        // The load limit guarantees at least one Empty slot, so this ends.
        for (std::size_t i = H{}(key) & mask;; i = (i + 1) & mask) {
            if (slots_[i].state == State::Empty) return npos;
            if (slots_[i].state == State::Full && slots_[i].key == key) return i;
        }
    }
    void place(const K& key, V value) {    // precondition: key is absent
        if ((size_ + tombstones_ + 1) * 10 > slots_.size() * 7)
            rehash((size_ + 1) * 2 > slots_.size() ? slots_.size() * 2 : slots_.size());
        const std::size_t mask = slots_.size() - 1;
        std::size_t i = H{}(key) & mask;
        while (slots_[i].state == State::Full) i = (i + 1) & mask;
        if (slots_[i].state == State::Deleted) --tombstones_;
        slots_[i].state = State::Full;
        slots_[i].key = key;
        slots_[i].value = std::move(value);
        ++size_;
    }
    void rehash(std::size_t newCap) {
        std::vector<Slot> old = std::move(slots_);
        slots_ = std::vector<Slot>(newCap);
        size_ = tombstones_ = 0;
        for (auto& s : old)
            if (s.state == State::Full) place(s.key, std::move(s.value));
    }

    std::vector<Slot> slots_;
    std::size_t size_ = 0, tombstones_ = 0;
};
}
