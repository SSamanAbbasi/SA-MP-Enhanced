#pragma once
#include <windows.h>
#include <filesystem>
#include <string>
#include <string_view>

namespace sampe {
bool runtime_available(HMODULE module = nullptr);
std::wstring session_profile();

class RuntimeFile {
public:
    RuntimeFile() = default;
    RuntimeFile(const RuntimeFile&) = delete;
    RuntimeFile& operator=(const RuntimeFile&) = delete;
    ~RuntimeFile() { release(); }
    bool prepare(const std::filesystem::path& game, HMODULE module = nullptr);
    bool release() noexcept;
private:
    HANDLE directory_ = INVALID_HANDLE_VALUE;
    HANDLE reader_ = INVALID_HANDLE_VALUE;
    std::filesystem::path path_;
    BY_HANDLE_FILE_INFORMATION created_{};
    bool owned_{};
};

class OfflineSession {
public:
    ~OfflineSession();
    bool running() const noexcept { return process_ != nullptr; }
    bool finished() const noexcept;
    std::wstring start(const std::filesystem::path& game, const std::filesystem::path& profile,
                       std::wstring_view flags);
    DWORD finish();
private:
    RuntimeFile file_;
    HANDLE process_{};
};
}
