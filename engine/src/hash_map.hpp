// Hash map from a 64-bit key to an int, written for this project.
// Open addressing with linear probing; the table doubles at 70% full.
#pragma once
#include <cstdint>
#include <vector>

namespace pd {

class HashMap {
public:
    explicit HashMap(size_t expected = 16) {
        size_t capacity = 16;
        while (capacity * 7 < expected * 10) capacity *= 2;
        slots_.resize(capacity);
    }

    // Returns the value for key, inserting `fallback` first if the key is new.
    int& get_or_insert(uint64_t key, int fallback) {
        if ((size_ + 1) * 10 > slots_.size() * 7) grow();
        Slot& slot = slots_[locate(key)];
        if (!slot.used) {
            slot = {key, fallback, true};
            ++size_;
        }
        return slot.value;
    }

    const int* find(uint64_t key) const {
        const Slot& slot = slots_[locate(key)];
        return slot.used ? &slot.value : nullptr;
    }

    bool contains(uint64_t key) const { return find(key) != nullptr; }
    size_t size() const { return size_; }

private:
    struct Slot {
        uint64_t key = 0;
        int value = 0;
        bool used = false;
    };

    // Spreads similar keys across the table (the finaliser of splitmix64).
    static uint64_t mix(uint64_t x) {
        x ^= x >> 30;
        x *= 0xbf58476d1ce4e5b9ULL;
        x ^= x >> 27;
        x *= 0x94d049bb133111ebULL;
        return x ^ (x >> 31);
    }

    size_t locate(uint64_t key) const {
        const size_t mask = slots_.size() - 1;
        size_t i = mix(key) & mask;
        while (slots_[i].used && slots_[i].key != key) i = (i + 1) & mask;
        return i;
    }

    void grow() {
        std::vector<Slot> old(slots_.size() * 2);
        old.swap(slots_);
        for (const Slot& slot : old) {
            if (slot.used) slots_[locate(slot.key)] = slot;
        }
    }

    std::vector<Slot> slots_;
    size_t size_ = 0;
};

}  // namespace pd
