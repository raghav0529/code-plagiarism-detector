// Small assert-based tests. Exit code 0 means every check passed.
#include <algorithm>
#include <cstdio>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

#include "../src/detector.hpp"
#include "../src/fingerprint.hpp"
#include "../src/hash_map.hpp"
#include "../src/heap.hpp"
#include "../src/lexer.hpp"
#include "../src/matcher.hpp"
#include "../src/union_find.hpp"

static int failures = 0;
static int checks = 0;
#define CHECK(condition)                                                \
    do {                                                                \
        ++checks;                                                       \
        if (!(condition)) {                                             \
            ++failures;                                                 \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition);    \
        }                                                               \
    } while (0)

using namespace pd;

static const std::string SUM = R"(
    static int sumEven(int[] values) {
        int total = 0;
        for (int i = 0; i < values.length; i++) {
            if (values[i] % 2 == 0) {
                total += values[i];
            }
        }
        return total;
    }
)";
static const std::string SUM_RENAMED = R"(
    // totally my own work
    static int addUp(int[] arr) {
        int s = 0;                       /* start */
        for (int idx = 0; idx < arr.length; idx++) {
            if (arr[idx] % 2 == 0) { s += arr[idx]; }
        }
        return s;
    }
)";
static const std::string REVERSE = R"(
    static String reverse(String word) {
        StringBuilder out = new StringBuilder();
        int position = word.length() - 1;
        while (position >= 0) {
            out.append(word.charAt(position));
            position--;
        }
        return out.toString();
    }
)";
static const std::string PRIMES = R"(
    static boolean isPrime(long n) {
        if (n < 2) return false;
        for (long d = 2; d * d <= n; d++)
            if (n % d == 0) return false;
        return true;
    }
)";

static std::string cls(const std::string& body) { return "class Main {" + body + "}"; }

static void test_lexer() {
    CHECK(lex_java("int total = 5;").code == lex_java("int x=99 ; // hi").code);
    CHECK(lex_java("int x;").code != lex_java("long x;").code);
    CHECK(lex_java("").size() == 0);
    CHECK(lex_java("\xEF\xBB\xBFimport a.b;\nint x;").code == lex_java("int x;").code);  // byte order mark
    CHECK(lex_java("  /* only a comment */  // and another\n").size() == 0);
    CHECK(lex_java("import java.util.*;\npackage a.b;\n").size() == 0);
    CHECK(lex_java("import java.util.*; class A {}").code == lex_java("class A {}").code);
    CHECK(lex_java("x = \"a // not a comment\";").size() == 4);
    CHECK(lex_java("x = '\\'';").size() == 4);
    CHECK(lex_java("x = \"\"\"\n a \"quote\" \n\"\"\";\ny").line.back() == 4);
    CHECK(lex_java("x = 1.5e-3 + 0x1F;").size() == 6);
    CHECK(lex_java("a >>>= 2;").size() == 4);
    CHECK(lex_java("\n\nint x;").line.front() == 3);
    // Broken input must not crash or loop.
    CHECK(lex_java("\"never closed\nint x;").size() == 4);
    CHECK(lex_java("/* never closed").size() == 0);
    CHECK(lex_java("'").size() == 1);
    CHECK(lex_java("} ) ] # ` \\").size() == 3);
}

static void test_fingerprints() {
    std::mt19937 random(7);
    std::vector<uint32_t> code(500);
    for (uint32_t& c : code) c = random() % 20;
    const size_t k = 5, w = 4;
    const auto hashes = kgram_hashes(code, k);
    CHECK(hashes.size() == code.size() - k + 1);
    for (size_t i = 0; i < hashes.size(); i += 37) {
        const std::vector<uint32_t> slice(code.begin() + i, code.begin() + i + k);
        CHECK(kgram_hashes(slice, k).front() == hashes[i]);  // rolling equals direct
    }
    const auto prints = winnow(hashes, w);
    for (size_t start = 0; start + w <= hashes.size(); ++start) {
        const uint64_t smallest = *std::min_element(hashes.begin() + start, hashes.begin() + start + w);
        CHECK(std::any_of(prints.begin(), prints.end(), [&](const Fingerprint& p) {
            return p.position >= start && p.position < start + w && p.hash == smallest;
        }));
    }
    CHECK(kgram_hashes({1, 2}, 5).empty());
    CHECK(winnow({9, 3, 8}, 10).size() == 1);
}

static void test_structures() {
    std::mt19937_64 random(11);
    HashMap map;
    std::unordered_map<uint64_t, int> reference;
    for (int i = 0; i < 5000; ++i) {
        const uint64_t key = random() % 3000;
        const int got = map.get_or_insert(key, i);
        CHECK(got == reference.emplace(key, i).first->second);
    }
    CHECK(map.size() == reference.size());
    CHECK(!map.contains(999999));

    MaxHeap<int, std::less<int>> heap;
    std::vector<int> values(1000);
    for (int& v : values) heap.push(v = static_cast<int>(random() % 100));
    std::sort(values.rbegin(), values.rend());
    for (int v : values) CHECK(heap.pop() == v);
    CHECK(heap.empty());

    UnionFind sets(6);
    sets.join(0, 1);
    sets.join(2, 3);
    sets.join(1, 3);
    CHECK(sets.find(0) == sets.find(2));
    CHECK(sets.find(4) != sets.find(5));
}

static void test_matcher() {
    const std::vector<uint32_t> a = {1, 2, 3, 4, 5, 9, 6, 7, 8};
    const std::vector<uint32_t> b = {6, 7, 8, 0, 1, 2, 3, 4, 5};  // same parts, swapped
    const std::vector<bool> open_a(a.size()), open_b(b.size());
    const auto blocks = match_blocks(a, open_a, b, open_b, 3);
    CHECK(blocks.size() == 2);
    CHECK(blocks[0].length == 5 && blocks[0].a == 0 && blocks[0].b == 4);
    CHECK(blocks[1].length == 3 && blocks[1].a == 6 && blocks[1].b == 0);
    CHECK(match_blocks(a, open_a, b, open_b, 6).empty());
    CHECK(match_blocks({}, {}, b, open_b, 3).empty());

    // No token is ever counted twice, even in very repetitive input.
    const std::vector<uint32_t> ones(50, 1), fewer(20, 1);
    size_t matched = 0;
    for (const Block& block : match_blocks(ones, std::vector<bool>(50), fewer, std::vector<bool>(20), 3)) {
        matched += block.length;
    }
    CHECK(matched == 20);

    std::vector<bool> masked(a.size());
    masked[2] = true;
    for (const Block& block : match_blocks(a, masked, a, masked, 2)) {
        CHECK(block.a > 2 || block.a + block.length <= 2);
    }
}

static void test_detect() {
    Options options;
    options.cutoff = 0.6;

    Result r = detect({cls(SUM), cls(SUM_RENAMED)}, "", options);  // renamed variables
    CHECK(r.pairs.size() == 1 && r.pairs[0].score > 0.95);
    CHECK(r.groups.size() == 1 && r.groups[0].size() == 2);

    r = detect({cls(SUM + REVERSE + PRIMES), cls(PRIMES + SUM + REVERSE)}, "", options);  // reordered
    CHECK(r.pairs.size() == 1 && r.pairs[0].score > 0.95);

    r = detect({cls(SUM), cls(REVERSE)}, "", options);  // unrelated
    CHECK(r.groups.empty());
    CHECK(r.pairs.empty() || r.pairs[0].score < 0.3);

    r = detect({"", cls(SUM), std::string("a\0b", 3)}, "", options);
    CHECK(r.files[0].status == "empty");
    CHECK(r.files[2].status == "not_text");
    CHECK(r.pairs.empty());

    r = detect({}, "", options);
    CHECK(r.pairs.empty() && r.possible_pairs == 0);

    Options small = options;
    small.max_tokens = 10;
    r = detect({cls(SUM), cls(SUM)}, "", small);
    CHECK(r.files[0].status == "too_large" && r.pairs.empty());

    // Code handed out to everyone does not count.
    r = detect({cls(SUM + REVERSE), cls(SUM + PRIMES)}, cls(SUM), options);
    CHECK(r.pairs.empty() || r.pairs[0].score < 0.3);

    // A template the whole class shares does not suggest pairs in a big class.
    std::mt19937 random(3);
    const char* const words[] = {"+", "-", "*", "/", "(", ")", "if", "while", "return", ";", "{",
                                 "}", "=", "<", ">", "x", "7", "for", "new", "[", "]", "."};
    std::vector<std::string> templated;
    for (int f = 0; f < 10; ++f) {
        std::string own;
        for (int word = 0; word < 300; ++word) own += std::string(words[random() % 22]) + " ";
        templated.push_back(cls(SUM + own));
    }
    r = detect(templated, "", options);
    CHECK(r.compared_pairs == 0 && r.possible_pairs == 45);

    // A copying ring larger than the common-code limit is still reported.
    r = detect(std::vector<std::string>(12, cls(SUM + REVERSE)), "", options);
    CHECK(r.pairs.size() == 66 && r.groups.size() == 1 && r.groups[0].size() == 12);

    // Short constructs that also appear in the starter are not taken from students.
    const std::string loops = "class S { void f() { for (int i = 0; i < n; i++) { if (i > 0) { i++; } } } }";
    r = detect({cls(SUM), cls(SUM)}, loops, options);
    CHECK(r.pairs.size() == 1 && r.pairs[0].score > 0.99 && r.files[0].counted > 40);
    CHECK(detect({cls(SUM), cls(SUM)}, "", options).pairs.size() == 1);

    // A starter method pasted three times is removed three times.
    const std::string thrice = cls(SUM + SUM + SUM);
    r = detect({thrice, thrice}, cls(SUM), options);
    CHECK(r.pairs.empty() && r.files[0].counted < 12);

    // Requiring more shared fingerprints skips weakly linked pairs.
    Options strict = options;
    strict.min_shared = 0.99;
    r = detect({cls(SUM + REVERSE), cls(SUM + PRIMES)}, "", strict);
    CHECK(r.compared_pairs == 0);

    // The heap returns the closest pair first and respects the limit.
    Options top = options;
    top.top = 1;
    r = detect({cls(SUM + REVERSE), cls(SUM + PRIMES), cls(SUM + REVERSE)}, "", top);
    CHECK(r.pairs.size() == 1 && r.pairs[0].a == 0 && r.pairs[0].b == 2);

    Options listed = options;
    listed.only_pairs = {{1, 0}};
    r = detect({cls(SUM), cls(SUM_RENAMED), cls(SUM)}, "", listed);
    CHECK(r.pairs.size() == 1 && r.pairs[0].a == 0 && r.pairs[0].b == 1);

    CHECK(to_json(detect({}, "", options)) ==
          "{\"files\":[],\"pairs\":[],\"groups\":[],\"scored_pairs\":0,\"possible_pairs\":0,\"compared_pairs\":0}");
}

int main() {
    test_lexer();
    test_fingerprints();
    test_structures();
    test_matcher();
    test_detect();
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
