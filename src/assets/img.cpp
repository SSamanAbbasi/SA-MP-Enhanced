#include "sampe/assets/img.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <string_view>
#include <vector>

namespace sampe::assets {
namespace {

constexpr std::uint64_t sector_bytes = 2048;
constexpr std::size_t header_bytes = 8;
constexpr std::size_t directory_entry_bytes = 32;
constexpr std::uint32_t max_directory_entries = 262'144;

struct Entry {
    std::uint64_t start;
    std::uint64_t end;
    std::uint32_t index;
    std::array<unsigned char, 24> name;
};

std::uint32_t read_le16(const unsigned char* bytes) {
    return std::uint32_t{bytes[0]} | (std::uint32_t{bytes[1]} << 8);
}

std::uint32_t read_le32(const unsigned char* bytes) {
    return read_le16(bytes) | (read_le16(bytes + 2) << 16);
}

bool read_name(const std::array<unsigned char, directory_entry_bytes>& row, Entry& entry) {
    const auto name_start = row.begin() + 8;
    const auto name_end = std::find(name_start, row.end(), 0);
    if (name_start == name_end || name_end == row.end()) {
        return false;
    }

    auto output = entry.name.begin();
    for (auto cursor = name_start; cursor != name_end; ++cursor) {
        const auto byte = *cursor;
        if (byte < 32 || byte == 127 || byte == '/' || byte == '\\' || byte == ':') {
            return false;
        }
        *output++ = static_cast<unsigned char>(byte >= 'A' && byte <= 'Z' ? byte + ('a' - 'A') : byte);
    }
    return entry.name[0] != '.' || (entry.name[1] != 0 && (entry.name[1] != '.' || entry.name[2] != 0));
}

} // namespace

ImgValidationReport validate_img(const std::filesystem::path& path) {
    std::error_code status_error;
    if (!std::filesystem::is_regular_file(path, status_error)) {
        return {ImgError::open_failed};
    }
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) {
        return {ImgError::open_failed};
    }
    const auto file_length = input.tellg();
    if (file_length < 0 || !input.seekg(0)) {
        return {ImgError::read_failed};
    }
    const auto archive_size = static_cast<std::uint64_t>(static_cast<std::streamoff>(file_length));
    std::array<unsigned char, header_bytes> header{};
    if (archive_size < header.size()) {
        return {ImgError::truncated_header};
    }
    if (!input.read(reinterpret_cast<char*>(header.data()), header.size())) {
        return {ImgError::read_failed};
    }
    if (std::string_view(reinterpret_cast<const char*>(header.data()), 4) != "VER2") {
        return {ImgError::unsupported_version};
    }

    const auto count = read_le32(header.data() + 4);
    if (count > max_directory_entries) {
        return {ImgError::entry_limit, count};
    }
    const auto directory_end = header.size() + std::uint64_t{count} * directory_entry_bytes;
    if (directory_end > archive_size) {
        return {ImgError::truncated_directory, count};
    }

    std::vector<Entry> entries;
    entries.reserve(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        std::array<unsigned char, directory_entry_bytes> row{};
        if (!input.read(reinterpret_cast<char*>(row.data()), row.size())) {
            return {ImgError::read_failed, count, index};
        }
        Entry entry{};
        if (!read_name(row, entry)) {
            return {ImgError::invalid_name, count, index};
        }

        const auto streaming_sectors = read_le16(row.data() + 4);
        const auto archive_sectors = read_le16(row.data() + 6);
        const auto stored_sectors = archive_sectors != 0 ? archive_sectors : streaming_sectors;
        if (stored_sectors == 0) {
            return {ImgError::empty_extent, count, index};
        }
        entry.start = read_le32(row.data()) * sector_bytes;
        entry.end = entry.start + stored_sectors * sector_bytes;
        if (entry.start < directory_end || entry.end > archive_size) {
            return {ImgError::extent_out_of_bounds, count, index};
        }
        entry.index = index;
        entries.push_back(entry);
    }

    std::ranges::sort(entries, {}, &Entry::start);
    for (std::size_t i = 1; i < entries.size(); ++i) {
        const auto& previous = entries[i - 1];
        const auto& current = entries[i];
        if (previous.end > current.start) {
            return {ImgError::overlapping_extents, count, previous.index, current.index};
        }
    }

    std::ranges::sort(entries, {}, &Entry::name);
    for (std::size_t i = 1; i < entries.size(); ++i) {
        const auto& previous = entries[i - 1];
        const auto& current = entries[i];
        if (previous.name == current.name) {
            return {ImgError::duplicate_name, count, previous.index, current.index};
        }
    }
    return {ImgError::none, count};
}

const wchar_t* img_error_message(const ImgError error) noexcept {
    switch (error) {
    case ImgError::none: return L"IMG directory is structurally valid.";
    case ImgError::open_failed: return L"Could not open the IMG as a regular file.";
    case ImgError::read_failed: return L"Could not read the IMG directory.";
    case ImgError::truncated_header: return L"IMG header is incomplete.";
    case ImgError::unsupported_version: return L"Archive does not have a San Andreas VER2 header.";
    case ImgError::entry_limit: return L"IMG directory exceeds the 262,144-entry inspection limit.";
    case ImgError::truncated_directory: return L"IMG directory extends beyond the file.";
    case ImgError::invalid_name: return L"IMG entry has an invalid or unterminated filename.";
    case ImgError::empty_extent: return L"IMG entry does not allocate any sectors.";
    case ImgError::extent_out_of_bounds: return L"IMG entry overlaps the directory or extends beyond the file.";
    case ImgError::overlapping_extents: return L"IMG entries occupy overlapping sectors.";
    case ImgError::duplicate_name: return L"IMG entries have duplicate filenames.";
    }
    return L"Unknown IMG validation result.";
}

} // namespace sampe::assets
