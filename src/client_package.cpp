#include "sampe/client_package.hpp"
#include "sampe/installation.hpp"
#include "sampe/preflight.hpp"

namespace sampe {
namespace {
namespace fs = std::filesystem;

bool valid_host(std::wstring_view host) {
    if (host.empty() || host.size() > 253 || host.back() == L'.') return false;
    size_t label = 0;
    wchar_t last{};
    for (wchar_t c : host) {
        if (c == L'.') {
            if (!label || last == L'-') return false;
            label = 0;
        } else {
            if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
                  (c >= L'0' && c <= L'9') || (c == L'-' && label))) return false;
            if (++label > 63) return false;
        }
        last = c;
    }
    return last != L'-';
}

bool native_game(const fs::path& game) {
    const auto files = inspect_installation(game);
    using enum BinaryStatus;
    return (files[0].status == x86_candidate || files[0].status == known_modified)
        && files[1].status == x86_candidate && files[2].status == x86_candidate;
}

bool unextended(const fs::path& game) {
    std::error_code ec;
    fs::directory_iterator it(game, ec);
    if (ec) return false;
    for (; it != fs::directory_iterator(); it.increment(ec)) {
        if (ec) return false;
        const auto& path = it->path();
        if (!_wcsicmp(path.extension().c_str(), L".asi")) return false;
        for (auto block : {L"dinput8.dll", L"scripts", L"plugins", L"update"})
            if (!_wcsicmp(path.filename().c_str(), block)) return false;
    }
    return !ec;
}
}

fs::path launcher_root() {
    std::wstring path(32768, L'\0');
    const DWORD n = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!n || n >= path.size()) return {};
    path.resize(n);
    return fs::path(path).parent_path();
}

std::optional<ClientPackage> read_package(const fs::path& root) {
    if (!root.is_absolute()) return std::nullopt;
    const auto config = root / L"sampe.ini";
    std::error_code ec;
    if (!fs::exists(config, ec) && !ec) return std::nullopt;
    auto read = [&](const wchar_t* key) {
        wchar_t value[1024]{};
        const auto n = GetPrivateProfileStringW(L"Session", key, L"", value, 1024, config.c_str());
        return n == 1023 ? std::wstring{} : std::wstring(value, n);
    };
    ClientPackage package;
    package.root = root;
    package.server = read(L"Server");
    package.port = parse_port(read(L"Port"));
    package.player = read(L"PlayerName");
    const auto profile = read(L"PrivateProfile");
    if (!profile.empty()) package.profile = (root / profile).lexically_normal();
    return package;
}

bool ClientPackage::valid() const {
    return root.is_absolute() && profile.is_absolute() && valid_host(server) &&
        port && port <= 65535 && valid_player_name(player);
}

std::wstring ClientPackage::endpoint() const {
    return valid() ? server + L":" + std::to_wstring(port) : std::wstring{};
}

bool ClientPackage::check_client() const {
    return valid() && native_game(client()) && unextended(client()) &&
        check_resources(client(), profile).allowed;
}

bool ClientPackage::check_offline() const {
    std::error_code ec;
    const auto scripts = offline() / L"scripts";
    return valid() && native_game(offline()) && check_resources(offline(), profile).allowed &&
        matches_file(offline() / L"dinput8.dll", loader_digest) &&
        fs::is_directory(scripts, ec) && !fs::exists(scripts / L"sampe-runtime.asi", ec) && !ec;
}

HANDLE start_client(const fs::path& game, const std::wstring& endpoint) {
    const auto separator = endpoint.find(L':');
    const std::wstring_view address = endpoint;
    if (!game.is_absolute() || separator == address.npos || !valid_host(address.substr(0, separator)) ||
        !parse_port(address.substr(separator + 1))) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return nullptr;
    }
    const auto launcher = game / L"samp.exe";
    std::wstring arguments = L"\"" + launcher.wstring() + L"\" " + endpoint;
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(launcher.c_str(), arguments.data(), nullptr, nullptr, FALSE, 0,
            nullptr, game.c_str(), &startup, &process)) return nullptr;
    CloseHandle(process.hThread);
    return process.hProcess;
}

bool ClientSettings::apply(const fs::path& game, std::wstring_view player, const wchar_t* key) {
    if (!game.is_absolute() || !valid_player_name(player)) return false;
    restore();
    entries_[0].applied = (game / L"gta_sa.exe").wstring();
    entries_[1].applied = player;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, key, 0, nullptr, 0, KEY_QUERY_VALUE | KEY_SET_VALUE,
            nullptr, &key_, nullptr) != ERROR_SUCCESS) return false;
    for (auto& entry : entries_) {
        entry.previous.resize(32768);
        DWORD bytes = static_cast<DWORD>(entry.previous.size() * sizeof(wchar_t));
        const auto rc = RegGetValueW(key_, nullptr, entry.name, RRF_RT_REG_SZ, nullptr,
            entry.previous.data(), &bytes);
        if (rc != ERROR_FILE_NOT_FOUND && (rc != ERROR_SUCCESS || bytes < 2 || bytes % 2)) {
            restore();
            return false;
        }
        entry.present = rc == ERROR_SUCCESS;
        entry.previous.resize(entry.present ? bytes / sizeof(wchar_t) - 1 : 0);
        if (entry.present && entry.previous == entry.applied) continue;
        if (RegSetValueExW(key_, entry.name, 0, REG_SZ, reinterpret_cast<const BYTE*>(entry.applied.c_str()),
                static_cast<DWORD>((entry.applied.size() + 1) * sizeof(wchar_t))) != ERROR_SUCCESS) {
            restore();
            return false;
        }
        entry.changed = true;
    }
    return true;
}

void ClientSettings::restore() noexcept {
    if (!key_) return;
    for (auto& entry : entries_) {
        if (!entry.changed) continue;
        entry.changed = false;
        wchar_t buffer[32768]{};
        DWORD bytes = sizeof(buffer);
        if (RegGetValueW(key_, nullptr, entry.name, RRF_RT_REG_SZ, nullptr, buffer, &bytes) != ERROR_SUCCESS ||
            bytes != (entry.applied.size() + 1) * sizeof(wchar_t) || entry.applied != buffer) continue;
        if (entry.present) {
            RegSetValueExW(key_, entry.name, 0, REG_SZ, reinterpret_cast<const BYTE*>(entry.previous.c_str()),
                static_cast<DWORD>((entry.previous.size() + 1) * sizeof(wchar_t)));
        } else RegDeleteValueW(key_, entry.name);
    }
    RegCloseKey(key_);
    key_ = nullptr;
}
} // namespace sampe
