// Finds the matching blocks of two token lists, longest first.
//
// One dynamic-programming pass records every maximal common run of at least
// min_match tokens. A max-heap then hands them out longest first; a run that
// overlaps a block already taken is trimmed and pushed back. Because runs can
// come from anywhere in either file, moved functions still match.
#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

#include "heap.hpp"

namespace pd {

struct Block {
    size_t a;       // first token in file A
    size_t b;       // first token in file B
    size_t length;  // tokens
};

struct ShorterRun {
    bool operator()(const Block& x, const Block& y) const {
        if (x.length != y.length) return x.length < y.length;
        if (x.a != y.a) return x.a > y.a;  // ties: earliest first, so output is stable
        return x.b > y.b;
    }
};

// mask_a[i] true means token i is starter or common code and must not match.
inline std::vector<Block> match_blocks(const std::vector<uint32_t>& a, const std::vector<bool>& mask_a,
                                       const std::vector<uint32_t>& b, const std::vector<bool>& mask_b,
                                       size_t min_match) {
    const size_t n = a.size(), m = b.size();
    std::vector<Block> taken;
    if (n == 0 || m == 0 || min_match == 0) return taken;

    // Masked tokens get codes that no token has, so they never equal anything.
    std::vector<uint32_t> left = a, right = b;
    for (size_t i = 0; i < n; ++i) if (mask_a[i]) left[i] = UINT32_MAX;
    for (size_t j = 0; j < m; ++j) if (mask_b[j]) right[j] = UINT32_MAX - 1;

    // current[j + 1] = length of the common run ending at a[i] and b[j]. Each row
    // needs only the one before it: O(m) memory, plus the runs found. The inner
    // loop has no branches, so the compiler can fill several cells at once.
    MaxHeap<Block, ShorterRun> runs;
    std::vector<int32_t> previous(m + 1, 0), current(m + 1, 0);
    const int32_t enough = static_cast<int32_t>(std::min<size_t>(min_match, INT32_MAX));
    for (size_t i = 0; i <= n; ++i) {
        // Past the last token nothing matches, so every open run ends there.
        const uint32_t token = i < n ? left[i] : UINT32_MAX;
        const uint32_t* const other = right.data();
        const int32_t* const before = previous.data();
        int32_t* const now = current.data();
        int32_t ended = before[m] >= enough;  // did a long run stop at this row?
        for (size_t j = 0; j < m; ++j) {
            const int32_t equal = -static_cast<int32_t>(other[j] == token);  // all ones or zero
            now[j + 1] = (before[j] + 1) & equal;
            ended |= -static_cast<int32_t>(before[j] >= enough) & ~equal;
        }
        if (ended) {
            for (size_t j = 1; j <= m; ++j) {
                if (before[j] >= enough && (j == m || now[j + 1] == 0)) {
                    const size_t length = static_cast<size_t>(before[j]);
                    runs.push({i - length, j - length, length});
                }
            }
        }
        previous.swap(current);
    }

    std::vector<bool> used_a(n, false), used_b(m, false);
    while (!runs.empty()) {
        const Block run = runs.pop();
        bool whole = true;
        for (size_t t = 0; t < run.length && whole; ++t) {
            whole = !used_a[run.a + t] && !used_b[run.b + t];
        }
        if (whole) {
            for (size_t t = 0; t < run.length; ++t) used_a[run.a + t] = used_b[run.b + t] = true;
            taken.push_back(run);
            continue;
        }
        size_t start = 0;  // push back the still-free pieces that are long enough
        for (size_t t = 0; t <= run.length; ++t) {
            if (t == run.length || used_a[run.a + t] || used_b[run.b + t]) {
                if (t - start >= min_match) runs.push({run.a + start, run.b + start, t - start});
                start = t + 1;
            }
        }
    }
    return taken;
}

}  // namespace pd
