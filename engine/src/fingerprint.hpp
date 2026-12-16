// Rabin-Karp rolling hashes over k tokens, then winnowing to keep a subset.
#pragma once
#include <cstdint>
#include <vector>

namespace pd {

// 2^61 - 1 is prime. A prime modulus avoids the known inputs that force
// collisions when hashes simply overflow 64 bits.
constexpr uint64_t HASH_MOD = (1ULL << 61) - 1;
constexpr uint64_t HASH_BASE = 1000003;

inline uint64_t mul_mod(uint64_t a, uint64_t b) {
    const unsigned __int128 product = static_cast<unsigned __int128>(a) * b;
    uint64_t result = static_cast<uint64_t>(product & HASH_MOD) +
                      static_cast<uint64_t>(product >> 61);
    return result >= HASH_MOD ? result - HASH_MOD : result;
}

// hashes[i] is the hash of code[i .. i+k-1]. Each step is O(1).
inline std::vector<uint64_t> kgram_hashes(const std::vector<uint32_t>& code, size_t k) {
    std::vector<uint64_t> hashes;
    if (k == 0 || code.size() < k) return hashes;
    hashes.reserve(code.size() - k + 1);
    uint64_t top = 1;  // HASH_BASE^(k-1)
    for (size_t i = 1; i < k; ++i) top = mul_mod(top, HASH_BASE);
    uint64_t h = 0;
    for (size_t i = 0; i < code.size(); ++i) {
        if (i >= k) h = (h + HASH_MOD - mul_mod(code[i - k], top)) % HASH_MOD;
        h = (mul_mod(h, HASH_BASE) + code[i]) % HASH_MOD;
        if (i + 1 >= k) hashes.push_back(h);
    }
    return hashes;
}

struct Fingerprint {
    uint64_t hash;
    size_t position;  // index of the first token of the k-gram
};

// Winnowing (Schleimer, Wilkerson and Aiken, 2003): from every window of w
// hashes keep the smallest, taking the rightmost on ties. Any shared run of at
// least w + k - 1 tokens is then guaranteed to share a fingerprint.
inline std::vector<Fingerprint> winnow(const std::vector<uint64_t>& hashes, size_t w) {
    std::vector<Fingerprint> kept;
    if (hashes.empty() || w == 0) return kept;
    const size_t window = w < hashes.size() ? w : hashes.size();
    std::vector<size_t> queue;  // positions whose hashes increase from head to tail
    queue.reserve(hashes.size());
    size_t head = 0;
    for (size_t i = 0; i < hashes.size(); ++i) {
        while (queue.size() > head && hashes[queue.back()] >= hashes[i]) queue.pop_back();
        queue.push_back(i);
        if (i + 1 < window) continue;
        while (queue[head] + window <= i) ++head;
        const size_t smallest = queue[head];
        if (kept.empty() || kept.back().position != smallest) {
            kept.push_back({hashes[smallest], smallest});
        }
    }
    return kept;
}

}  // namespace pd
