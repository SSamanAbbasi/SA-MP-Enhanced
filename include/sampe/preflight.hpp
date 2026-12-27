#pragma once
#include <filesystem>
#include <string>
#include <span>
#include <string_view>

namespace sampe {
// Public Ultimate ASI Loader v10.1.4 Win32 release.
inline constexpr std::string_view loader_digest =
    "7212baab459e5bd9b648f03afa11d29869a71d8a1578e679f7479ca0bcbd83fa";
bool matches_file(const std::filesystem::path& path, std::string_view expected);
bool matches_bytes(std::span<const unsigned char> bytes, std::string_view expected);
struct Preflight {
    bool allowed;
    std::wstring message;
};

Preflight check_resources(const std::filesystem::path& game, const std::filesystem::path& profile);
Preflight launch_preflight(const std::filesystem::path& game, bool require_profile = false);
}
