#pragma once
#include <filesystem>
#include <string>

namespace sampe {
struct Preflight {
    bool allowed;
    std::wstring message;
};

Preflight check_resources(const std::filesystem::path& game, const std::filesystem::path& profile);
Preflight launch_preflight(const std::filesystem::path& game, bool require_profile = false);
}
