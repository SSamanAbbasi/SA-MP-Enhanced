#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>

namespace sampe::assets {

enum class ImgError {
    none,
    open_failed,
    read_failed,
    truncated_header,
    unsupported_version,
    entry_limit,
    truncated_directory,
    invalid_name,
    empty_extent,
    extent_out_of_bounds,
    overlapping_extents,
    duplicate_name,
};

struct ImgValidationReport {
    ImgError error = ImgError::none;
    std::uint32_t entry_count = 0;
    // Error positions refer to zero-based indices in the archive directory.
    std::optional<std::uint32_t> entry = std::nullopt;
    std::optional<std::uint32_t> other_entry = std::nullopt;

    [[nodiscard]] bool ok() const noexcept { return error == ImgError::none; }
};

// Reads the directory only. Success establishes structural consistency.
[[nodiscard]] ImgValidationReport validate_img(const std::filesystem::path& path);
[[nodiscard]] const wchar_t* img_error_message(ImgError error) noexcept;

} // namespace sampe::assets
