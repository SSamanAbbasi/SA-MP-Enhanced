#pragma once
#include <filesystem>
#include <span>
#include <string>

namespace sampe::assets {
struct MapReport {
    std::filesystem::path file;
    size_t line{};
    std::wstring message;
    size_t records{};
    bool ok() const { return message.empty(); }
};
MapReport validate_maps(std::span<const std::filesystem::path> paths);
}
