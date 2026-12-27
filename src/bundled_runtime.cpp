#include "sampe/bundled_runtime.hpp"
#include "sampe/installation.hpp"
#include "sampe/preflight.hpp"

#include <algorithm>
#include <array>
#include <vector>

namespace sampe {
namespace {
namespace fs = std::filesystem;
using Bytes = std::span<const unsigned char>;

Bytes resource(HMODULE module, WORD id) {
    auto item = FindResourceW(module, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!item) return {};
    const auto data = LoadResource(module, item);
    const auto ptr = data ? static_cast<const unsigned char*>(LockResource(data)) : nullptr;
    if (!ptr) return {};
    return {ptr, SizeofResource(module, item)};
}

std::string_view digest(HMODULE module) {
    const auto bytes = resource(module, 202);
    if (bytes.size() != 64) return {};
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

bool same_file(HANDLE file, const BY_HANDLE_FILE_INFORMATION& expected) {
    BY_HANDLE_FILE_INFORMATION actual{};
    return GetFileInformationByHandle(file, &actual) &&
        !(actual.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
        actual.dwVolumeSerialNumber == expected.dwVolumeSerialNumber &&
        actual.nFileIndexHigh == expected.nFileIndexHigh && actual.nFileIndexLow == expected.nFileIndexLow;
}

bool remove_created(HANDLE file) {
    FILE_DISPOSITION_INFO disposition{TRUE};
    return SetFileInformationByHandle(file, FileDispositionInfo, &disposition, sizeof(disposition)) != FALSE;
}

bool valid_flags(std::wstring_view flags) {
    unsigned seen = 0;
    constexpr std::array<std::wstring_view, 4> choices{L"timers", L"frames", L"mouse", L"d3d9"};
    while (!flags.empty()) {
        const auto comma = flags.find(L',');
        const auto it = std::ranges::find(choices, flags.substr(0, comma));
        if (it == choices.end()) return false;
        const unsigned bit = 1u << (it - choices.begin());
        if (seen & bit) return false;
        seen |= bit;
        if (comma == flags.npos) return true;
        flags.remove_prefix(comma + 1);
    }
    return false;
}

std::wstring child_environment(const fs::path& profile, std::wstring_view flags) {
    auto env = GetEnvironmentStringsW();
    if (!env) return {};
    struct Guard { LPWCH ptr; ~Guard() { FreeEnvironmentStringsW(ptr); } } guard{env};
    std::vector<std::wstring> vars;
    for (auto p = env; *p; p += wcslen(p) + 1) {
        if (_wcsnicmp(p, L"SAMPE_", 6)) vars.emplace_back(p);
    }
    vars.push_back(L"SAMPE_LOCAL_PROFILE=" + profile.wstring());
    vars.emplace_back(L"SAMPE_ENGINE_FIXES=").append(flags);
    if (flags.find(L"mouse") != flags.npos) vars.emplace_back(L"SAMPE_WINDOW_FIXES=capture");
    std::ranges::sort(vars, [](const auto& a, const auto& b) { return _wcsicmp(a.c_str(), b.c_str()) < 0; });
    std::wstring block;
    for (const auto& entry : vars) block.append(entry).push_back(0);
    block.push_back(0);
    return block;
}
}

std::wstring session_profile() {
    std::wstring value(32768, 0);
    const auto length = GetEnvironmentVariableW(L"SAMPE_LOCAL_PROFILE", value.data(),
        static_cast<DWORD>(value.size()));
    if (!length || length >= value.size()) return {};
    value.resize(length);
    return value;
}

bool runtime_available(HMODULE module) {
    const auto data = resource(module, 201);
    return !data.empty() && matches_bytes(data, digest(module));
}

bool RuntimeFile::prepare(const fs::path& game, HMODULE module) {
    if (directory_ != INVALID_HANDLE_VALUE || !runtime_available(module)) return false;
    const auto scripts = game / L"scripts";
    path_ = scripts / L"sampe-runtime.asi";
    directory_ = CreateFileW(scripts.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (directory_ == INVALID_HANDLE_VALUE) return false;
    BY_HANDLE_FILE_INFORMATION folder{};
    if (!GetFileInformationByHandle(directory_, &folder) ||
        (folder.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
        !(folder.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
        release();
        return false;
    }
    // Never replace an installed plugin, even one with the same name.
    HANDLE writer = CreateFileW(path_.c_str(), GENERIC_WRITE | DELETE, 0, nullptr, CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (writer == INVALID_HANDLE_VALUE) { release(); return false; }
    const auto data = resource(module, 201);
    DWORD written{};
    owned_ = GetFileInformationByHandle(writer, &created_) &&
        WriteFile(writer, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) &&
        written == data.size();
    if (!owned_) remove_created(writer);
    CloseHandle(writer);
    if (owned_) {
        reader_ = CreateFileW(path_.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
            OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (reader_ != INVALID_HANDLE_VALUE && same_file(reader_, created_) &&
            matches_file(path_, digest(module))) return true;
    }
    release();
    return false;
}

bool RuntimeFile::release() noexcept {
    if (reader_ != INVALID_HANDLE_VALUE) {
        CloseHandle(reader_);
        reader_ = INVALID_HANDLE_VALUE;
    }
    bool ok = true;
    if (owned_) {
        const HANDLE file = CreateFileW(path_.c_str(), FILE_READ_ATTRIBUTES | DELETE, 0, nullptr,
            OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        ok = file != INVALID_HANDLE_VALUE && same_file(file, created_) && remove_created(file);
        if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
        owned_ = false;
    }
    if (directory_ != INVALID_HANDLE_VALUE) {
        CloseHandle(directory_);
        directory_ = INVALID_HANDLE_VALUE;
    }
    return ok;
}

std::wstring OfflineSession::start(const fs::path& directory, const fs::path& profile,
                                   std::wstring_view flags) {
    if (running()) return L"An offline session is already running.";
    if (!valid_flags(flags)) return L"Select at least one runtime option.";
    if (!profile.is_absolute()) return L"Select a private test profile.";
    std::error_code ec;
    const auto game = fs::canonical(directory, ec);
    if (ec) return L"Choose the private offline game folder.";
    const auto check = check_resources(game, profile);
    if (!check.allowed) return check.message;
    const auto files = inspect_installation(game);
    using enum BinaryStatus;
    if ((files[0].status != x86_candidate && files[0].status != known_modified) ||
        files[1].status != x86_candidate || files[2].status != x86_candidate)
        return L"Expected a native x86 test installation.";
    if (!matches_file(game / L"dinput8.dll", loader_digest))
        return L"Select the staged offline copy with the verified ASI loader.";
    auto environment = child_environment(profile, flags);
    if (environment.empty()) return L"Could not prepare the offline environment.";
    const auto exe = game / L"gta_sa.exe";
    if (!file_.prepare(game))
        return L"Could not stage the built-in runtime. Check the scripts folder, permissions or an existing ASI.";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION child{};
    if (!CreateProcessW(exe.c_str(), nullptr, nullptr, nullptr, FALSE, CREATE_UNICODE_ENVIRONMENT,
            environment.data(), game.c_str(), &startup, &child)) {
        const auto error = GetLastError();
        if (!file_.release()) return L"Launch failed. Check the temporary runtime in scripts.";
        return L"Offline launch failed. Windows error " + std::to_wstring(error);
    }
    CloseHandle(child.hThread);
    process_ = child.hProcess;
    return {};
}

OfflineSession::~OfflineSession() { if (running()) finish(); }

bool OfflineSession::finished() const noexcept {
    return process_ && WaitForSingleObject(process_, 0) == WAIT_OBJECT_0;
}

DWORD OfflineSession::finish() {
    if (!process_) return ERROR_INVALID_HANDLE;
    DWORD code = ERROR_PROCESS_ABORTED;
    if (WaitForSingleObject(process_, INFINITE) == WAIT_OBJECT_0) GetExitCodeProcess(process_, &code);
    CloseHandle(process_);
    process_ = nullptr;
    return file_.release() ? code : ERROR_CANNOT_MAKE;
}
} // namespace sampe
