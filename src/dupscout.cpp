#include "dupscout.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <fstream>
#include <future>
#include <iomanip>
#include <map>
#include <sstream>
#include <stdexcept>
#include <thread>

namespace dupscout {
namespace {

std::string json_escape(const std::string& value) {
    std::ostringstream out;
    for (const char ch : value) {
        switch (ch) {
            case '\\': out << "\\\\"; break;
            case '"': out << "\\\""; break;
            case '\n': out << "\\n"; break;
            default: out << ch;
        }
    }
    return out.str();
}

std::string readable_size(std::uint64_t bytes) {
    static constexpr std::array<const char*, 5> units{"B", "KB", "MB", "GB", "TB"};
    double value = static_cast<double>(bytes);
    std::size_t unit = 0;
    while (value >= 1024.0 && unit + 1 < units.size()) {
        value /= 1024.0;
        ++unit;
    }
    std::ostringstream out;
    out << std::fixed << std::setprecision(unit == 0 ? 0 : 1) << value << " " << units[unit];
    return out.str();
}

}  // namespace

std::uint64_t hash_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("Could not read: " + path.string());
    constexpr std::uint64_t offset = 14695981039346656037ULL;
    constexpr std::uint64_t prime = 1099511628211ULL;
    std::uint64_t hash = offset;
    // Keep the worker stack small. Some systems give async worker threads a
    // much smaller stack than the main thread.
    std::array<char, 64 * 1024> buffer{};
    while (input) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const auto count = input.gcount();
        for (std::streamsize i = 0; i < count; ++i) {
            hash ^= static_cast<unsigned char>(buffer[static_cast<std::size_t>(i)]);
            hash *= prime;
        }
    }
    return hash;
}

bool files_equal(const std::filesystem::path& left, const std::filesystem::path& right) {
    if (std::filesystem::file_size(left) != std::filesystem::file_size(right)) return false;
    std::ifstream left_file(left, std::ios::binary);
    std::ifstream right_file(right, std::ios::binary);
    if (!left_file || !right_file) return false;
    std::array<char, 64 * 1024> left_buffer{};
    std::array<char, 64 * 1024> right_buffer{};
    while (left_file && right_file) {
        left_file.read(left_buffer.data(), static_cast<std::streamsize>(left_buffer.size()));
        right_file.read(right_buffer.data(), static_cast<std::streamsize>(right_buffer.size()));
        const auto left_count = left_file.gcount();
        if (left_count != right_file.gcount()) return false;
        if (!std::equal(left_buffer.begin(), left_buffer.begin() + left_count, right_buffer.begin())) return false;
    }
    return true;
}

ScanResult find_duplicates(const std::filesystem::path& root, std::uintmax_t min_size, unsigned int threads) {
    if (!std::filesystem::exists(root) || !std::filesystem::is_directory(root)) {
        throw std::runtime_error("Scan path is not a directory: " + root.string());
    }
    ScanResult result;
    std::map<std::uintmax_t, std::vector<std::filesystem::path>> by_size;
    const auto options = std::filesystem::directory_options::skip_permission_denied;
    std::error_code iterator_error;
    for (std::filesystem::recursive_directory_iterator it(root, options, iterator_error), end; it != end; it.increment(iterator_error)) {
        if (iterator_error) {
            result.warnings.push_back(iterator_error.message());
            iterator_error.clear();
            continue;
        }
        std::error_code file_error;
        if (!it->is_regular_file(file_error)) continue;
        const auto size = it->file_size(file_error);
        if (file_error) {
            result.warnings.push_back(it->path().string() + ": " + file_error.message());
            continue;
        }
        ++result.files_scanned;
        result.bytes_scanned += size;
        if (size >= min_size) by_size[size].push_back(it->path());
    }

    struct Candidate { std::filesystem::path path; std::uintmax_t size; };
    std::vector<Candidate> candidates;
    for (const auto& [size, paths] : by_size) {
        if (paths.size() > 1) for (const auto& path : paths) candidates.push_back({path, size});
    }
    if (threads == 0) threads = std::max(1u, std::thread::hardware_concurrency());
    threads = candidates.empty() ? 1 : std::min<unsigned int>(threads, static_cast<unsigned int>(candidates.size()));
    std::atomic<std::size_t> next{0};
    std::vector<std::future<std::vector<std::tuple<std::uintmax_t, std::uint64_t, std::filesystem::path>>>> futures;
    for (unsigned int i = 0; i < threads; ++i) {
        futures.push_back(std::async(std::launch::async, [&] {
            std::vector<std::tuple<std::uintmax_t, std::uint64_t, std::filesystem::path>> local;
            while (true) {
                const auto index = next.fetch_add(1);
                if (index >= candidates.size()) break;
                try {
                    local.emplace_back(candidates[index].size, hash_file(candidates[index].path), candidates[index].path);
                } catch (const std::exception&) {
                    // A file can disappear during a scan; skip it without aborting other work.
                }
            }
            return local;
        }));
    }
    std::map<std::pair<std::uintmax_t, std::uint64_t>, std::vector<std::filesystem::path>> by_hash;
    for (auto& future : futures) {
        for (auto& [size, hash, path] : future.get()) by_hash[{size, hash}].push_back(std::move(path));
    }

    for (const auto& [key, paths] : by_hash) {
        if (paths.size() < 2) continue;
        std::vector<std::vector<std::filesystem::path>> exact_groups;
        for (const auto& path : paths) {
            bool placed = false;
            for (auto& group : exact_groups) {
                if (files_equal(group.front(), path)) {
                    group.push_back(path);
                    placed = true;
                    break;
                }
            }
            if (!placed) exact_groups.push_back({path});
        }
        for (auto& group : exact_groups) {
            if (group.size() < 2) continue;
            std::sort(group.begin(), group.end());
            result.reclaimable_bytes += key.first * (group.size() - 1);
            result.groups.push_back({key.first, std::move(group)});
        }
    }
    std::sort(result.groups.begin(), result.groups.end(), [](const auto& left, const auto& right) {
        return left.file_size * (left.files.size() - 1) > right.file_size * (right.files.size() - 1);
    });
    return result;
}

std::string to_json(const ScanResult& result) {
    std::ostringstream out;
    out << "{\n  \"files_scanned\": " << result.files_scanned << ",\n  \"bytes_scanned\": " << result.bytes_scanned
        << ",\n  \"reclaimable_bytes\": " << result.reclaimable_bytes << ",\n  \"duplicate_groups\": [";
    for (std::size_t i = 0; i < result.groups.size(); ++i) {
        if (i) out << ",";
        out << "\n    {\"file_size\": " << result.groups[i].file_size << ", \"files\": [";
        for (std::size_t j = 0; j < result.groups[i].files.size(); ++j) {
            if (j) out << ", ";
            out << "\"" << json_escape(result.groups[i].files[j].string()) << "\"";
        }
        out << "]}";
    }
    out << "\n  ],\n  \"warnings\": [";
    for (std::size_t i = 0; i < result.warnings.size(); ++i) {
        if (i) out << ", ";
        out << "\"" << json_escape(result.warnings[i]) << "\"";
    }
    out << "]\n}\n";
    return out.str();
}

std::string to_text(const ScanResult& result) {
    std::ostringstream out;
    out << "DupScout scanned " << result.files_scanned << " files (" << readable_size(result.bytes_scanned) << ")\n"
        << "Exact duplicate groups: " << result.groups.size() << "\nPotential space to reclaim: " << readable_size(result.reclaimable_bytes) << "\n";
    for (std::size_t i = 0; i < result.groups.size(); ++i) {
        out << "\nGroup " << i + 1 << " — " << readable_size(result.groups[i].file_size) << " each\n";
        for (const auto& path : result.groups[i].files) out << "  " << path.string() << "\n";
    }
    return out.str();
}

}  // namespace dupscout
