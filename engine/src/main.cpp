// Command line:  engine LIST_FILE [--starter FILE] [--k N] [--w N] [--min-match N]
//                [--cutoff X] [--common-share X] [--common-floor N]
//                [--min-shared X] [--max-tokens N] [--top N] [--pairs FILE]
// LIST_FILE holds one source path per line. JSON goes to stdout; file numbers in
// it are line numbers of LIST_FILE, starting at 0.
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#include "detector.hpp"

namespace {

std::string read_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open " + path);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc < 2) throw std::runtime_error("usage: engine LIST_FILE [options]");
        pd::Options options;
        std::string starter;
        for (int i = 2; i < argc; i += 2) {
            const std::string name = argv[i];
            if (i + 1 >= argc) throw std::runtime_error("missing value for " + name);
            const std::string value = argv[i + 1];
            if (name == "--starter") starter = read_file(value);
            else if (name == "--k") options.k = std::stoul(value);
            else if (name == "--w") options.w = std::stoul(value);
            else if (name == "--min-match") options.min_match = std::stoul(value);
            else if (name == "--cutoff") options.cutoff = std::stod(value);
            else if (name == "--common-share") options.common_share = std::stod(value);
            else if (name == "--common-floor") options.common_floor = std::stoul(value);
            else if (name == "--min-shared") options.min_shared = std::stod(value);
            else if (name == "--max-tokens") options.max_tokens = std::stoul(value);
            else if (name == "--top") options.top = std::stoul(value);
            else if (name == "--pairs") {
                std::ifstream pairs(value);
                if (!pairs) throw std::runtime_error("cannot open " + value);
                for (int a, b; pairs >> a >> b;) options.only_pairs.emplace_back(a, b);
            }
            else throw std::runtime_error("unknown option " + name);
        }
        std::ifstream list(argv[1]);
        if (!list) throw std::runtime_error("cannot open the list file");
        std::vector<std::string> sources;
        for (std::string path; std::getline(list, path);) {
            if (!path.empty() && path.back() == '\r') path.pop_back();
            if (!path.empty()) sources.push_back(read_file(path));
        }
        std::cout << pd::to_json(pd::detect(sources, starter, options)) << '\n';
        return 0;
    } catch (const std::length_error& error) {
        std::cerr << "engine: " << error.what() << '\n';
        return 3;
    } catch (const std::exception& error) {
        std::cerr << "engine: " << error.what() << '\n';
        return 1;
    }
}
