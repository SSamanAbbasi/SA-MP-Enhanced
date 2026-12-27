#pragma once
#include "sampe/settings.hpp"
#include <windows.h>
#include <array>
#include <filesystem>
#include <optional>

namespace sampe {
struct ClientPackage {
    std::filesystem::path root;
    std::filesystem::path profile;
    std::wstring server;
    std::wstring player;
    unsigned port{};
    bool valid() const;
    std::wstring endpoint() const;
    std::filesystem::path client() const { return root / L"client"; }
    std::filesystem::path offline() const { return root / L"offline"; }
    bool check_client() const;
    bool check_offline() const;
};

std::filesystem::path launcher_root();
std::optional<ClientPackage> read_package(const std::filesystem::path& root);
// The caller owns the returned process handle. On failure use GetLastError.
HANDLE start_client(const std::filesystem::path& game, const std::wstring& endpoint);

// The stock browser reads these values from HKCU. Hold the overrides for
// the Enhanced session and leave any later changes by the user alone.
class ClientSettings {
public:
    ClientSettings() = default;
    ClientSettings(const ClientSettings&) = delete;
    ClientSettings& operator=(const ClientSettings&) = delete;
    ~ClientSettings() { restore(); }
    bool apply(const std::filesystem::path& game, std::wstring_view player,
               const wchar_t* key = samp_key);
    void restore() noexcept;
private:
    struct Entry {
        const wchar_t* name;
        std::wstring previous;
        std::wstring applied;
        bool present{};
        bool changed{};
    };
    HKEY key_{};
    std::array<Entry, 2> entries_{{{L"gta_sa_exe"}, {L"PlayerName"}}};
};
} // namespace sampe
