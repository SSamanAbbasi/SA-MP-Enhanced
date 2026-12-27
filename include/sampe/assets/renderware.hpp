#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>

namespace sampe::assets {

enum class RenderWareError {
    none,
    open_failed,
    read_failed,
    resource_limit,
    unsupported_format,
    unsupported_version,
    truncated,
    invalid_chunk,
    invalid_frame,
    invalid_geometry,
    invalid_vertex,
    invalid_triangle,
    invalid_material,
    invalid_bounds,
    invalid_atomic,
    invalid_name,
    duplicate_name,
    invalid_raster,
    invalid_dimensions,
    invalid_mip,
};

struct RenderWareReport {
    RenderWareError error = RenderWareError::none;
    std::uint64_t offset = 0;
    std::wstring message;

    [[nodiscard]] bool ok() const noexcept { return error == RenderWareError::none; }
};

// Each payload contains one complete chunk, without archive sector padding.
[[nodiscard]] RenderWareReport validate_dff(std::span<const std::uint8_t> payload);
[[nodiscard]] RenderWareReport validate_txd(std::span<const std::uint8_t> payload);
[[nodiscard]] RenderWareReport validate_renderware(const std::filesystem::path& path);

} // namespace sampe::assets
