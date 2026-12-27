#include "sampe/settings.hpp"

#include <windows.h>

#include <array>
#include <iostream>

namespace {

bool check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
    }
    return condition;
}

bool test_player_name(const wchar_t* key) {
    using sampe::PlayerNameResult;
    constexpr std::wstring_view first = L"Ab3[]()$@._=";
    constexpr std::wstring_view max_length = L"abcdefghijklmnopqrst";
    if (!check(sampe::load_player_name(key).empty(), "Missing player name should be empty.") ||
        !check(sampe::valid_player_name(L"Ab3"), "A three-character player name should be accepted.") ||
        !check(sampe::save_player_name(first, key) == PlayerNameResult::saved &&
            sampe::load_player_name(key) == first, "A valid player name should round-trip.") ||
        !check(sampe::save_player_name(max_length, key) == PlayerNameResult::saved &&
            sampe::load_player_name(key) == max_length, "A 20-character player name should round-trip.")) {
        return false;
    }

    for (const auto invalid : std::array<std::wstring_view, 7>{
            L"", L"Ab", L"abcdefghijklmnopqrstu", L"A B", L"A-b", L"سام", {L"Ada\0Bot", 7}}) {
        if (!check(sampe::save_player_name(invalid, key) == PlayerNameResult::invalid &&
                sampe::load_player_name(key) == max_length,
                "An invalid player name must not overwrite the saved name.")) {
            return false;
        }
    }

    constexpr wchar_t bad_value[] = L"Invalid name";
    if (RegSetKeyValueW(HKEY_CURRENT_USER, key, L"PlayerName", REG_SZ,
            bad_value, sizeof(bad_value)) != ERROR_SUCCESS) {
        return false;
    }
    return check(sampe::load_player_name(key).empty(), "Invalid legacy data should be ignored.") &&
        check(sampe::save_player_name(first, key) == PlayerNameResult::saved &&
            sampe::load_player_name(key) == first, "Saving a valid name should recover invalid data.");
}

} // namespace

int main(int argc, char** argv) {
    const std::wstring path = L"Software\\SA-MP Enhanced Test " +
        std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64());
    HKEY key{};
    DWORD disposition{};
    if (RegCreateKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, nullptr, REG_OPTION_VOLATILE,
            KEY_QUERY_VALUE, nullptr, &key, &disposition) != ERROR_SUCCESS) {
        return 1;
    }
    RegCloseKey(key);
    if (disposition != REG_CREATED_NEW_KEY) {
        return 1;
    }
    struct Cleanup {
        const std::wstring& key;
        ~Cleanup() { RegDeleteKeyW(HKEY_CURRENT_USER, key.c_str()); }
    } cleanup{path};
    const auto name = path.c_str();
    if (argc > 1) {
        return std::string_view(argv[1]) == "--player-name" && test_player_name(name) ? 0 : 1;
    }

    using sampe::PortList;
    const auto empty = sampe::load_settings(name);
    if (!check(empty.directory.empty() && empty.recent.empty() && empty.favorites.empty(),
            "A new settings key should load defaults.") ||
        !check(sampe::parse_port(L"1") == 1 && sampe::parse_port(L"65535") == 65535 &&
            sampe::parse_port(L"0") == 0 && sampe::parse_port(L"65536") == 0 &&
            sampe::parse_port(L"1:2") == 0, "Port validation failed.")) {
        return 1;
    }

    const std::wstring folder = L"D:\\آزمایش SA-MP";
    if (!check(sampe::save_directory(folder, name), "Could not persist a Unicode path.") ||
        !check(!sampe::save_directory(L"relative", name), "Accepted a relative path.")) {
        return 1;
    }
    for (unsigned port = 7770; port <= 7780; ++port) {
        if (!check(sampe::remember_port(PortList::recent, port, name), "Could not save recent port.")) {
            return 1;
        }
    }
    if (!check(sampe::remember_port(PortList::recent, 7775, name), "Could not promote recent port.") ||
        !check(sampe::remember_port(PortList::favorites, 7775, name), "Could not save favorite port.") ||
        !check(sampe::remember_port(PortList::favorites, 17777, name), "Could not save second favorite.") ||
        !check(sampe::forget_favorite(7775, name), "Could not remove favorite port.")) {
        return 1;
    }
    const auto restored = sampe::load_settings(name);
    if (!check(restored.directory == folder, "The installation path changed on reload.") ||
        !check(restored.recent == std::vector<unsigned>{7775, 7780, 7779, 7778, 7777, 7776, 7774, 7773},
            "Recent ports were not bounded, deduplicated and restored in order.") ||
        !check(restored.favorites == std::vector<unsigned>{17777},
            "Favorites were not restored independently.")) {
        return 1;
    }

    std::array<DWORD, 5> malformed{0, 17777, 17777, 65536, 1};
    if (RegSetKeyValueW(HKEY_CURRENT_USER, name, L"FavoriteLocalPorts", REG_BINARY,
            malformed.data(), sizeof(malformed)) != ERROR_SUCCESS ||
        RegSetKeyValueW(HKEY_CURRENT_USER, name, L"RecentLocalPorts", REG_BINARY,
            malformed.data(), 3) != ERROR_SUCCESS) {
        return 1;
    }
    const auto recovered = sampe::load_settings(name);
    return check(recovered.directory == folder && recovered.recent.empty() &&
        recovered.favorites == std::vector<unsigned>{17777, 1},
        "Malformed values should be ignored without discarding other settings.") ? 0 : 1;
}
