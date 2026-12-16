#include "lexer.hpp"

#include <cstring>

namespace pd {
namespace {

const char* const KEYWORDS[] = {
    "abstract", "assert", "boolean", "break", "byte", "case", "catch", "char",
    "class", "const", "continue", "default", "do", "double", "else", "enum",
    "extends", "final", "finally", "float", "for", "goto", "if", "implements",
    "import", "instanceof", "int", "interface", "long", "native", "new",
    "package", "private", "protected", "public", "return", "short", "static",
    "strictfp", "super", "switch", "synchronized", "this", "throw", "throws",
    "transient", "try", "void", "volatile", "while", "true", "false", "null"};
constexpr uint32_t KEYWORD_BASE = 100;

// Longest operators first, so ">>>=" is not read as ">>" then ">=".
const char* const OPERATORS[] = {
    ">>>=", "<<=", ">>=", ">>>", "...", "->", "::", "++", "--", "&&", "||",
    "==",   "!=",  "<=",  ">=",  "+=",  "-=", "*=", "/=", "%=", "&=", "|=",
    "^=",   "<<",  ">>",  "{",   "}",   "(",  ")",  "[",  "]",  ";",  ",",
    ".",    "@",   "=",   ">",   "<",   "!",  "~",  "?",  ":",  "+",  "-",
    "*",    "/",   "&",   "|",   "^",   "%"};
constexpr uint32_t OPERATOR_BASE = 200;

bool is_digit(unsigned char c) { return c >= '0' && c <= '9'; }
bool is_name_start(unsigned char c) {
    // Bytes above 127 are parts of UTF-8 letters, which Java allows in names.
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' ||
           c == '$' || c >= 128;
}
bool is_name_part(unsigned char c) { return is_name_start(c) || is_digit(c); }

uint32_t word_code(const std::string& word) {
    uint32_t i = 0;
    for (const char* keyword : KEYWORDS) {
        if (word == keyword) return KEYWORD_BASE + i;
        ++i;
    }
    return TOK_ID;
}

}  // namespace

Tokens lex_java(const std::string& s) {
    Tokens out;
    const size_t n = s.size();
    size_t i = s.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;  // skip a byte order mark
    uint32_t line = 1;
    bool skipping_statement = false;  // inside "package ...;" or "import ...;"

    auto peek = [&](size_t at) -> unsigned char {
        return at < n ? static_cast<unsigned char>(s[at]) : 0;
    };
    auto emit = [&](uint32_t code, uint32_t at_line) {
        if (skipping_statement) return;
        out.code.push_back(code);
        out.line.push_back(at_line);
    };

    while (i < n) {
        const unsigned char c = peek(i);
        if (c == '\n') {
            ++line;
            ++i;
        } else if (c <= ' ') {
            ++i;
        } else if (c == '/' && peek(i + 1) == '/') {
            while (i < n && s[i] != '\n') ++i;
        } else if (c == '/' && peek(i + 1) == '*') {
            i += 2;
            while (i < n && !(s[i] == '*' && peek(i + 1) == '/')) {
                if (s[i] == '\n') ++line;
                ++i;
            }
            i = i < n ? i + 2 : n;
        } else if (c == '"' && peek(i + 1) == '"' && peek(i + 2) == '"') {
            const uint32_t start = line;
            i += 3;
            while (i < n && !(s[i] == '"' && peek(i + 1) == '"' && peek(i + 2) == '"')) {
                if (s[i] == '\\' && i + 1 < n) ++i;
                if (s[i] == '\n') ++line;
                ++i;
            }
            i = i < n ? i + 3 : n;
            emit(TOK_STRING, start);
        } else if (c == '"' || c == '\'') {
            // An unclosed quote ends at the line break, so broken files still lex.
            ++i;
            while (i < n && s[i] != static_cast<char>(c) && s[i] != '\n') {
                if (s[i] == '\\' && i + 1 < n && s[i + 1] != '\n') ++i;
                ++i;
            }
            if (i < n && s[i] == static_cast<char>(c)) ++i;
            emit(c == '"' ? TOK_STRING : TOK_CHAR, line);
        } else if (is_digit(c) || (c == '.' && is_digit(peek(i + 1)))) {
            const bool hex = c == '0' && (peek(i + 1) == 'x' || peek(i + 1) == 'X');
            while (i < n) {
                const unsigned char d = peek(i);
                if (is_name_part(d) || d == '.') {
                    ++i;
                } else if ((d == '+' || d == '-') && i > 0) {
                    const char before = s[i - 1];
                    const bool exponent = hex ? (before == 'p' || before == 'P')
                                              : (before == 'e' || before == 'E');
                    if (!exponent) break;
                    ++i;
                } else {
                    break;
                }
            }
            emit(TOK_NUMBER, line);
        } else if (is_name_start(c)) {
            const size_t start = i;
            while (i < n && is_name_part(peek(i))) ++i;
            const std::string word = s.substr(start, i - start);
            if (word == "package" || word == "import") skipping_statement = true;
            emit(word_code(word), line);
        } else {
            uint32_t index = 0;
            bool found = false;
            for (const char* op : OPERATORS) {
                const size_t length = std::strlen(op);
                if (s.compare(i, length, op) == 0) {
                    if (skipping_statement && c == ';') {
                        skipping_statement = false;
                    } else {
                        emit(OPERATOR_BASE + index, line);
                    }
                    i += length;
                    found = true;
                    break;
                }
                ++index;
            }
            if (!found) ++i;  // a byte Java has no use for
        }
    }
    return out;
}

}  // namespace pd
