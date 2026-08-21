#include "dupscout.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>

int main() {
    const auto root = std::filesystem::temp_directory_path() / "dupscout-test";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root / "nested");
    std::ofstream(root / "alpha.txt") << "same content";
    std::ofstream(root / "nested" / "alpha-copy.txt") << "same content";
    std::ofstream(root / "same-size-different.txt") << "other bytes!";
    std::ofstream(root / "unique.txt") << "unique";

    const auto result = dupscout::find_duplicates(root, 1, 2);
    assert(result.files_scanned == 4);
    assert(result.groups.size() == 1);
    assert(result.groups[0].files.size() == 2);
    assert(result.reclaimable_bytes == 12);
    assert(dupscout::files_equal(root / "alpha.txt", root / "nested" / "alpha-copy.txt"));
    assert(!dupscout::files_equal(root / "alpha.txt", root / "same-size-different.txt"));
    assert(dupscout::to_json(result).find("\"duplicate_groups\"") != std::string::npos);
    assert(dupscout::to_text(result).find("Exact duplicate groups: 1") != std::string::npos);
    std::filesystem::remove_all(root);
    std::cout << "All DupScout tests passed.\n";
}
