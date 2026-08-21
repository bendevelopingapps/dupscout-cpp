#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace dupscout {

struct DuplicateGroup {
    std::uintmax_t file_size{};
    std::vector<std::filesystem::path> files;
};

struct ScanResult {
    std::uint64_t files_scanned{};
    std::uint64_t bytes_scanned{};
    std::uint64_t reclaimable_bytes{};
    std::vector<DuplicateGroup> groups;
    std::vector<std::string> warnings;
};

std::uint64_t hash_file(const std::filesystem::path& path);
bool files_equal(const std::filesystem::path& left, const std::filesystem::path& right);
ScanResult find_duplicates(const std::filesystem::path& root, std::uintmax_t min_size = 1, unsigned int threads = 0);
std::string to_json(const ScanResult& result);
std::string to_text(const ScanResult& result);

}  // namespace dupscout
