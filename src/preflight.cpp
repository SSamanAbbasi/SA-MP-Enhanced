#include "sampe/preflight.hpp"
#include <windows.h>
#include <bcrypt.h>
#include <array>
#include <fstream>

namespace sampe {
namespace {
struct Hash {
    BCRYPT_ALG_HANDLE algorithm{};
    BCRYPT_HASH_HANDLE handle{};
    ~Hash() {
        if (handle) BCryptDestroyHash(handle);
        if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
    }
    bool start() {
        return BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 &&
            BCryptCreateHash(algorithm, &handle, nullptr, 0, nullptr, 0, 0) >= 0;
    }
    bool matches(std::string_view expected) {
        std::array<UCHAR, 32> digest{};
        if (BCryptFinishHash(handle, digest.data(), 32, 0) < 0) return false;
        constexpr char hex[] = "0123456789abcdef";
        std::string result;
        for (auto byte : digest) {
            result += hex[byte >> 4];
            result += hex[byte & 15];
        }
        return result == expected;
    }
};
}

bool matches_bytes(std::span<const unsigned char> bytes, std::string_view expected) {
    Hash hash;
    return hash.start() && BCryptHashData(hash.handle, const_cast<PUCHAR>(bytes.data()),
        static_cast<ULONG>(bytes.size()), 0) >= 0 && hash.matches(expected);
}

bool matches_file(const std::filesystem::path& path, std::string_view expected) {
    std::ifstream input(path, std::ios::binary);
    Hash hash;
    if (!input || !hash.start()) return false;
    std::array<UCHAR, 65536> buffer;
    while (input) {
        input.read(reinterpret_cast<char*>(buffer.data()), buffer.size());
        if (input.gcount() && BCryptHashData(hash.handle, buffer.data(),
            static_cast<ULONG>(input.gcount()), 0) < 0) return false;
    }
    return input.eof() && !input.bad() && hash.matches(expected);
}

Preflight check_resources(const std::filesystem::path& game, const std::filesystem::path& profile) {
    for (const auto name : {L"data/gta.dat", L"models/gta3.img", L"models/gta_int.img",
            L"models/player.img", L"anim/anim.img", L"samp.saa", L"SAMP/SAMP.img", L"SAMP/SAMPCOL.img"}) {
        const auto path = game / name;
        std::error_code ec;
        if (!std::filesystem::is_regular_file(path, ec) ||
            std::ifstream(path, std::ios::binary).peek() == EOF) {
            return {false, std::wstring(L"Missing, unreadable or empty resource: ") + name};
        }
    }
    if (profile.empty()) return {true, L"Resources present. No private binary profile selected."};
    std::error_code ec;
    if (!std::filesystem::is_regular_file(profile, ec) || std::filesystem::file_size(profile, ec) != 195)
        return {false, L"Missing or invalid private binary profile."};
    std::ifstream file(profile, std::ios::binary);
    for (const auto name : {L"gta_sa.exe", L"samp.dll", L"samp.exe"}) {
        std::string line(64, '\0');
        if (!file.read(line.data(), 64) || file.get() != '\n' ||
            line.find_first_not_of("0123456789abcdef") != std::string::npos)
            return {false, L"Invalid private binary profile."};
        if (!matches_file(game / name, line))
            return {false, std::wstring(L"Private profile mismatch or read failure: ") + name};
    }
    return {true, L"Resources present. Three files match the private test profile."};
}

Preflight launch_preflight(const std::filesystem::path& game, bool require_profile) {
    std::wstring path(32768, L'\0');
    const DWORD length = GetEnvironmentVariableW(L"SAMPE_LOCAL_PROFILE", path.data(),
        static_cast<DWORD>(path.size()));
    if (length >= path.size() || (!length && GetLastError() != ERROR_ENVVAR_NOT_FOUND))
        return {false, L"Invalid SAMPE_LOCAL_PROFILE."};
    path.resize(length);
    if (require_profile && path.empty())
        return {false, L"Runtime corrections require a private binary profile."};
    if (length && !std::filesystem::path(path).is_absolute())
        return {false, L"Select an absolute private profile path."};
    return check_resources(game, path);
}
}
