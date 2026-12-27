#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace sampe {

enum class PortList { recent, favorites };
enum class PlayerNameResult { saved, invalid, write_failed };

struct Settings {
    std::wstring directory;
    std::vector<unsigned> recent;
    std::vector<unsigned> favorites;
};

inline constexpr wchar_t settings_key[] = L"Software\\SA-MP Enhanced";
inline constexpr wchar_t samp_key[] = L"Software\\SAMP";
inline constexpr unsigned player_name_limit = 20;

unsigned parse_port(std::wstring_view text);
Settings load_settings(const wchar_t* key = settings_key);
bool save_directory(const std::wstring& directory, const wchar_t* key = settings_key);
bool remember_port(PortList list, unsigned port, const wchar_t* key = settings_key);
bool forget_favorite(unsigned port, const wchar_t* key = settings_key);
bool valid_player_name(std::wstring_view name);
std::wstring load_player_name(const wchar_t* key = samp_key);
PlayerNameResult save_player_name(std::wstring_view name, const wchar_t* key = samp_key);

} // namespace sampe
