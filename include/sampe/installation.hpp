#pragma once

#include <array>
#include <filesystem>
#include <string_view>

namespace sampe {

enum class BinaryStatus { missing, unreadable, unsupported, known_modified, x86_candidate };

struct BinaryResult {
    std::wstring_view name;
    BinaryStatus status;
};

BinaryStatus inspect_binary(const std::filesystem::path& path, bool require_dll);
std::array<BinaryResult, 3> inspect_installation(const std::filesystem::path& directory);
std::wstring_view status_text(BinaryStatus status);

} // namespace sampe
