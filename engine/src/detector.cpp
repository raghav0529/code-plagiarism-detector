#include "detector.hpp"

#include <algorithm>
#include <cstdio>
#include <stdexcept>

#include "fingerprint.hpp"
#include "hash_map.hpp"
#include "heap.hpp"
#include "lexer.hpp"
#include "matcher.hpp"
#include "union_find.hpp"

namespace pd {
namespace {

struct Prepared {
    Tokens tokens;
    std::vector<Fingerprint> prints;
    std::vector<bool> mask;  // true = starter code
};

struct LowerScore {
    bool operator()(const Pair& x, const Pair& y) const {
        if (x.score != y.score) return x.score < y.score;
        if (x.matched != y.matched) return x.matched < y.matched;
        if (x.a != y.a) return x.a > y.a;
        return x.b > y.b;
    }
};

void mask_range(std::vector<bool>& mask, size_t start, size_t length) {
    for (size_t i = start; i < start + length && i < mask.size(); ++i) mask[i] = true;
}

}  // namespace

Result detect(const std::vector<std::string>& sources, const std::string& starter, const Options& options) {
    const int n = static_cast<int>(sources.size());
    Result result;
    result.files.resize(n);
    result.possible_pairs = n > 1 ? static_cast<size_t>(n) * (n - 1) / 2 : 0;

    const std::vector<uint32_t> given = lex_java(starter).code;
    if (given.size() > options.max_tokens) throw std::length_error("the starter file is too long");
    const std::vector<bool> nothing_masked(given.size(), false);

    // 1. Lex and fingerprint each file, masking starter code.
    std::vector<Prepared> files(n);
    int usable = 0;
    for (int f = 0; f < n; ++f) {
        FileReport& report = result.files[f];
        if (sources[f].find('\0') != std::string::npos) {
            report.status = "not_text";
            continue;
        }
        Tokens tokens = lex_java(sources[f]);
        report.tokens = tokens.size();
        if (tokens.size() == 0) {
            report.status = "empty";
            continue;
        }
        if (tokens.size() > options.max_tokens) {
            report.status = "too_large";
            continue;
        }
        report.status = "ok";
        ++usable;
        Prepared& file = files[f];
        file.tokens = std::move(tokens);
        file.mask.assign(file.tokens.size(), false);
        // Only long runs shared with the starter are removed. Short ones, such as
        // a plain for loop header, are the student's own code too.
        // One pass uses each part of the starter once, so repeat until nothing new
        // is found: a student may have copied a starter method several times.
        for (;;) {
            const std::vector<Block> from_starter = match_blocks(file.tokens.code, file.mask, given,
                                                                 nothing_masked, options.starter_match);
            if (from_starter.empty()) break;
            for (const Block& block : from_starter) mask_range(file.mask, block.a, block.length);
        }
        for (const Fingerprint& print : winnow(kgram_hashes(file.tokens.code, options.k), options.w)) {
            if (!(file.mask[print.position] && file.mask[print.position + options.k - 1])) {
                file.prints.push_back(print);
            }
        }
    }

    // 2. Index: fingerprint -> the files that contain it, each file listed once.
    HashMap slot_of;
    std::vector<std::vector<int>> postings;
    for (int f = 0; f < n; ++f) {
        for (const Fingerprint& print : files[f].prints) {
            const int next = static_cast<int>(postings.size());
            const int slot = slot_of.get_or_insert(print.hash, next);
            if (slot == next) postings.emplace_back();
            if (postings[slot].empty() || postings[slot].back() != f) postings[slot].push_back(f);
        }
    }

    // 3. A fingerprint that much of the class shares (templates, input readers)
    // says nothing about who copied from whom, so it does not suggest a pair.
    // It still counts in the score, which keeps scores comparable across classes.
    const double limit =
        std::max(options.common_share * usable, static_cast<double>(options.common_floor));
    auto is_common = [&](size_t slot) { return postings[slot].size() > limit; };

    // 4. Candidate pairs: files that share at least one uncommon, unmasked fingerprint.
    // Two views: without common code (who shares something unusual) and with it
    // (who is nearly the same file, which a large copying ring would otherwise hide).
    std::vector<std::vector<int>> shared(n, std::vector<int>(n, 0));
    std::vector<std::vector<int>> shared_all(n, std::vector<int>(n, 0));
    std::vector<int> own(n, 0), own_all(n, 0);  // distinct fingerprints per file
    for (size_t slot = 0; slot < postings.size(); ++slot) {
        const bool common = is_common(slot);
        const std::vector<int>& list = postings[slot];
        for (size_t i = 0; i < list.size(); ++i) {
            ++own_all[list[i]];
            if (!common) ++own[list[i]];
            for (size_t j = i + 1; j < list.size(); ++j) {
                ++shared_all[list[i]][list[j]];
                if (!common) ++shared[list[i]][list[j]];
            }
        }
    }
    std::vector<std::vector<bool>> candidate(n, std::vector<bool>(n, false));
    for (int a = 0; a < n; ++a) {
        for (int b = a + 1; b < n; ++b) {
            const bool unusual = shared[a][b] > 0 && shared[a][b] >= options.min_shared * std::min(own[a], own[b]);
            const bool nearly_same =
                shared_all[a][b] > 0 && 2.0 * shared_all[a][b] >= options.near_copy * (own_all[a] + own_all[b]);
            candidate[a][b] = unusual || nearly_same;
        }
    }

    if (!options.only_pairs.empty()) {
        std::vector<std::vector<bool>> wanted(n, std::vector<bool>(n, false));
        for (const auto& [x, y] : options.only_pairs) {
            if (x >= 0 && y >= 0 && x < n && y < n) wanted[std::min(x, y)][std::max(x, y)] = true;
        }
        for (int a = 0; a < n; ++a) {
            for (int b = 0; b < n; ++b) candidate[a][b] = candidate[a][b] && wanted[a][b];
        }
    }

    // 5 and 6. Match each candidate pair, score it and keep it in the heap.
    for (int f = 0; f < n; ++f) {
        size_t counted = 0;
        for (bool masked : files[f].mask) counted += masked ? 0 : 1;
        result.files[f].counted = counted;
    }
    MaxHeap<Pair, LowerScore> ranked;
    UnionFind sets(n);
    std::vector<bool> linked(n, false);
    for (int a = 0; a < n; ++a) {
        for (int b = a + 1; b < n; ++b) {
            if (!candidate[a][b]) continue;
            ++result.compared_pairs;
            const std::vector<Block> blocks =
                match_blocks(files[a].tokens.code, files[a].mask, files[b].tokens.code, files[b].mask,
                             options.min_match);
            if (blocks.empty()) continue;
            Pair pair{a, b, 0.0, 0, {}};
            for (const Block& block : blocks) {
                pair.matched += block.length;
                const Tokens& ta = files[a].tokens;
                const Tokens& tb = files[b].tokens;
                pair.blocks.push_back({ta.line[block.a], ta.line[block.a + block.length - 1],
                                       tb.line[block.b], tb.line[block.b + block.length - 1], block.length});
            }
            std::sort(pair.blocks.begin(), pair.blocks.end(), [](const LineBlock& x, const LineBlock& y) {
                return x.a_start != y.a_start ? x.a_start < y.a_start : x.b_start < y.b_start;
            });
            const size_t total = result.files[a].counted + result.files[b].counted;
            pair.score = 2.0 * pair.matched / total;  // total > 0 because something matched
            if (pair.score >= options.cutoff) {
                sets.join(a, b);
                linked[a] = linked[b] = true;
            }
            ranked.push(std::move(pair));
            ++result.scored_pairs;
        }
    }
    while (!ranked.empty() && (options.top == 0 || result.pairs.size() < options.top)) {
        result.pairs.push_back(ranked.pop());
    }

    // 7. Groups of students connected by high-scoring pairs.
    std::vector<int> group_of(n, -1);
    for (int f = 0; f < n; ++f) {
        if (!linked[f]) continue;
        const int root = sets.find(f);
        if (group_of[root] < 0) {
            group_of[root] = static_cast<int>(result.groups.size());
            result.groups.emplace_back();
        }
        result.groups[group_of[root]].push_back(f);
    }
    std::stable_sort(result.groups.begin(), result.groups.end(),
                     [](const std::vector<int>& x, const std::vector<int>& y) { return x.size() > y.size(); });
    return result;
}

std::string to_json(const Result& r) {
    std::string out = "{\"files\":[";
    for (size_t i = 0; i < r.files.size(); ++i) {
        const FileReport& f = r.files[i];
        out += std::string(i ? "," : "") + "{\"status\":\"" + f.status + "\",\"tokens\":" +
               std::to_string(f.tokens) + ",\"counted\":" + std::to_string(f.counted) + "}";
    }
    out += "],\"pairs\":[";
    for (size_t i = 0; i < r.pairs.size(); ++i) {
        const Pair& p = r.pairs[i];
        char score[32];
        std::snprintf(score, sizeof score, "%.6f", p.score);
        out += std::string(i ? "," : "") + "{\"a\":" + std::to_string(p.a) + ",\"b\":" + std::to_string(p.b) +
               ",\"score\":" + score + ",\"matched\":" + std::to_string(p.matched) + ",\"blocks\":[";
        for (size_t j = 0; j < p.blocks.size(); ++j) {
            const LineBlock& k = p.blocks[j];
            out += std::string(j ? "," : "") + "[" + std::to_string(k.a_start) + "," + std::to_string(k.a_end) +
                   "," + std::to_string(k.b_start) + "," + std::to_string(k.b_end) + "," +
                   std::to_string(k.tokens) + "]";
        }
        out += "]}";
    }
    out += "],\"groups\":[";
    for (size_t i = 0; i < r.groups.size(); ++i) {
        out += i ? ",[" : "[";
        for (size_t j = 0; j < r.groups[i].size(); ++j) {
            out += (j ? "," : "") + std::to_string(r.groups[i][j]);
        }
        out += "]";
    }
    out += "],\"scored_pairs\":" + std::to_string(r.scored_pairs) +
           ",\"possible_pairs\":" + std::to_string(r.possible_pairs) +
           ",\"compared_pairs\":" + std::to_string(r.compared_pairs) + "}";
    return out;
}

}  // namespace pd
