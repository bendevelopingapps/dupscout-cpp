#include "dupscout.hpp"

#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: dupscout DIRECTORY [--min-size BYTES] [--threads N] [--json FILE]\n";
        return 2;
    }
    std::filesystem::path root = argv[1];
    std::uintmax_t min_size = 1;
    unsigned int threads = 0;
    std::string json_path;
    try {
        for (int i = 2; i < argc; ++i) {
            const std::string option = argv[i];
            if (option == "--min-size" && i + 1 < argc) min_size = std::stoull(argv[++i]);
            else if (option == "--threads" && i + 1 < argc) threads = static_cast<unsigned int>(std::stoul(argv[++i]));
            else if (option == "--json" && i + 1 < argc) json_path = argv[++i];
            else throw std::runtime_error("Unknown or incomplete option: " + option);
        }
        const auto result = dupscout::find_duplicates(root, min_size, threads);
        std::cout << dupscout::to_text(result);
        if (!json_path.empty()) {
            std::ofstream output(json_path);
            if (!output) throw std::runtime_error("Could not write JSON report: " + json_path);
            output << dupscout::to_json(result);
            std::cout << "JSON report: " << json_path << "\n";
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "DupScout error: " << error.what() << "\n";
        return 1;
    }
}
