// The whole pipeline: lex, fingerprint, filter, index, match, score, rank, group.
#pragma once
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace pd {

struct Options {
    size_t k = 5;                 // tokens per hashed k-gram
    size_t w = 4;                 // winnowing window
    size_t min_match = 24;        // shortest block that counts, in tokens
    double cutoff = 0.34;         // score at which a pair joins a copying group
    // A fingerprint in more than this share of files, and in more than
    // common_floor files, does not make two files a candidate pair.
    double common_share = 0.3;
    size_t common_floor = 8;      // keeps small copying rings in small classes visible
    double min_shared = 0.2;      // share of the smaller file's fingerprints a pair needs
    double near_copy = 0.8;       // files this alike overall are compared however common the code
    size_t starter_match = 12;    // shortest run shared with the starter that is removed
    size_t max_tokens = 20000;    // larger files are reported, not compared
    size_t top = 0;               // most pairs to return; 0 means all
    // If not empty, only these pairs are matched (used to measure accuracy).
    std::vector<std::pair<int, int>> only_pairs;
};

struct FileReport {
    std::string status;  // "ok", "empty", "not_text" or "too_large"
    size_t tokens = 0;
    size_t counted = 0;  // tokens left after starter code is removed
};

struct LineBlock {
    size_t a_start, a_end, b_start, b_end;  // 1-based source lines
    size_t tokens;
};

struct Pair {
    int a, b;  // file indexes, a < b
    double score;
    size_t matched;  // tokens
    std::vector<LineBlock> blocks;  // ordered by position in file A
};

struct Result {
    std::vector<FileReport> files;
    std::vector<Pair> pairs;               // highest score first
    size_t scored_pairs = 0;               // pairs with a match, before `top` cuts the list
    std::vector<std::vector<int>> groups;  // files linked by scores >= cutoff
    size_t possible_pairs = 0;
    size_t compared_pairs = 0;  // pairs the hash map could not rule out
};

// `starter` is code every student was given; pass an empty string if there is none.
// Throws std::length_error if the starter is longer than max_tokens.
Result detect(const std::vector<std::string>& sources, const std::string& starter, const Options& options);

std::string to_json(const Result& result);

}  // namespace pd
