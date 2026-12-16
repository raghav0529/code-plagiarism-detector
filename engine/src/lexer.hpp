// Turns Java source into a list of token codes. Comments, whitespace, package and
// import lines are dropped. Every name becomes the same ID token, so renaming a
// variable changes nothing. The source is only read as text, never compiled or run.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace pd {

struct Tokens {
    std::vector<uint32_t> code;  // one code per token
    std::vector<uint32_t> line;  // 1-based source line of each token
    size_t size() const { return code.size(); }
};

constexpr uint32_t TOK_ID = 1;
constexpr uint32_t TOK_NUMBER = 2;
constexpr uint32_t TOK_STRING = 3;
constexpr uint32_t TOK_CHAR = 4;

Tokens lex_java(const std::string& source);

}  // namespace pd
