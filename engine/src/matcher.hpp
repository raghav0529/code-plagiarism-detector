// Finds the matching blocks of two token lists, longest first.
//
// One dynamic-programming pass records every maximal common run of at least
// min_match tokens. A max-heap then hands them out longest first; a run that
// overlaps a block already taken is trimmed and pushed back. Because runs can
// come from anywhere in either file, moved functions still match.
#pragma once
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

    auto same = [&](size_t i, size_t j) { return a[i] == b[j] && !mask_a[i] && !mask_b[j]; };

    // row[j + 1] = length of the common run ending at a[i] and b[j]. Only one
    // row of the table is kept (filled right to left): O(m), plus the runs found.
    MaxHeap<Block, ShorterRun> runs;
    std::vector<uint32_t> row(m + 1, 0);
    for (size_t i = 0; i < n; ++i) {
        for (size_t j = m; j-- > 0;) {
            const uint32_t length = same(i, j) ? row[j] + 1 : 0;
            row[j + 1] = length;
            if (length >= min_match && (i + 1 == n || j + 1 == m || !same(i + 1, j + 1))) {
                runs.push({i + 1 - length, j + 1 - length, length});
            }
        }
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
