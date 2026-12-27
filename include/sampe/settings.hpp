#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace sampe {

enum class PortList { recent, favorites };

struct Settings {
    std::wstring directory;
    std::vector<unsigned> recent;
    std::vector<unsigned> favorites;
};

inline constexpr wchar_t settings_key[] = L"Software\\SA-MP Enhanced";

unsigned parse_port(std::wstring_view text);
Settings load_settings(const wchar_t* key = settings_key);
bool save_directory(const std::wstring& directory, const wchar_t* key = settings_key);
bool remember_port(PortList list, unsigned port, const wchar_t* key = settings_key);
bool forget_favorite(unsigned port, const wchar_t* key = settings_key);

} // namespace sampe
