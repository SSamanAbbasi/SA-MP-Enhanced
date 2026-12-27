#include "sampe/settings.hpp"

#include <windows.h>

#include <algorithm>
#include <array>
#include <filesystem>

namespace sampe {
namespace {

constexpr std::size_t max_ports = 8;
constexpr DWORD max_path_chars = 32768;
constexpr wchar_t directory_name[] = L"InstallationDirectory";

const wchar_t* value_name(PortList list) {
    return list == PortList::recent ? L"RecentLocalPorts" : L"FavoriteLocalPorts";
}

std::vector<unsigned> read_ports(PortList list, const wchar_t* key) {
    std::array<DWORD, max_ports> raw{};
    DWORD bytes = sizeof(raw);
    if (RegGetValueW(HKEY_CURRENT_USER, key, value_name(list), RRF_RT_REG_BINARY, nullptr,
            raw.data(), &bytes) != ERROR_SUCCESS || bytes % sizeof(DWORD) != 0) {
        return {};
    }

    std::vector<unsigned> ports;
    for (std::size_t index = 0; index < bytes / sizeof(DWORD); ++index) {
        const unsigned port = raw[index];
        if (port > 0 && port <= 65535 && std::ranges::find(ports, port) == ports.end()) {
            ports.push_back(port);
        }
    }
    return ports;
}

bool write_ports(PortList list, const std::vector<unsigned>& ports, const wchar_t* key) {
    std::array<DWORD, max_ports> raw{};
    std::ranges::copy(ports, raw.begin());
    const auto bytes = static_cast<DWORD>(ports.size() * sizeof(DWORD));
    return RegSetKeyValueW(HKEY_CURRENT_USER, key, value_name(list), REG_BINARY,
        raw.data(), bytes) == ERROR_SUCCESS;
}

} // namespace

unsigned parse_port(std::wstring_view text) {
    if (text.empty() || text.size() > 5) {
        return 0;
    }
    unsigned port = 0;
    for (const wchar_t digit : text) {
        if (digit < L'0' || digit > L'9') {
            return 0;
        }
        port = port * 10 + static_cast<unsigned>(digit - L'0');
    }
    return port <= 65535 ? port : 0;
}

Settings load_settings(const wchar_t* key) {
    Settings settings;
    DWORD bytes{};
    if (RegGetValueW(HKEY_CURRENT_USER, key, directory_name, RRF_RT_REG_SZ, nullptr,
            nullptr, &bytes) == ERROR_SUCCESS && bytes >= sizeof(wchar_t) &&
        bytes <= max_path_chars * sizeof(wchar_t) && bytes % sizeof(wchar_t) == 0) {
        std::wstring path(bytes / sizeof(wchar_t), L'\0');
        if (RegGetValueW(HKEY_CURRENT_USER, key, directory_name, RRF_RT_REG_SZ, nullptr,
                path.data(), &bytes) == ERROR_SUCCESS) {
            path.resize(std::char_traits<wchar_t>::length(path.c_str()));
            if (std::filesystem::path(path).is_absolute()) {
                settings.directory = std::move(path);
            }
        }
    }
    settings.recent = read_ports(PortList::recent, key);
    settings.favorites = read_ports(PortList::favorites, key);
    return settings;
}

bool save_directory(const std::wstring& directory, const wchar_t* key) {
    if (directory.size() >= max_path_chars || !std::filesystem::path(directory).is_absolute()) {
        return false;
    }
    return RegSetKeyValueW(HKEY_CURRENT_USER, key, directory_name, REG_SZ, directory.c_str(),
        static_cast<DWORD>((directory.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

bool remember_port(PortList list, unsigned port, const wchar_t* key) {
    if (port == 0 || port > 65535) {
        return false;
    }
    auto ports = read_ports(list, key);
    std::erase(ports, port);
    ports.insert(ports.begin(), port);
    if (ports.size() > max_ports) {
        ports.pop_back();
    }
    return write_ports(list, ports, key);
}

bool forget_favorite(unsigned port, const wchar_t* key) {
    auto ports = read_ports(PortList::favorites, key);
    if (std::erase(ports, port) == 0) {
        return true;
    }
    return write_ports(PortList::favorites, ports, key);
}

} // namespace sampe
