#include "sampe/client_package.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>

namespace {
namespace fs = std::filesystem;

bool check_handoff(const sampe::ClientPackage& package) {
    // The test executable doubles as a stand-in client, without a network or registry dependency.
    const auto client = package.client();
    if (!fs::create_directory(client)) return false;
    const auto exe = client / L"samp.exe";
    if (!fs::copy_file(sampe::launcher_root() / L"package_tests.exe", exe)) return false;
    if (sampe::start_client(client, L"play.example.test:7777 extra")) return false;
    const auto process = sampe::start_client(client, package.endpoint());
    if (!process) return false;
    DWORD code{};
    const bool ok = WaitForSingleObject(process, 5000) == WAIT_OBJECT_0 &&
        GetExitCodeProcess(process, &code) && code == 0;
    CloseHandle(process);
    return ok;
}

bool check_config(const fs::path& root) {
    if (sampe::read_package(root)) return false;
    const auto config = root / L"sampe.ini";
    {
        std::ofstream out(config);
        out << "[Session]\nServer=play.example.test\nPort=7777\nPlayerName=Example_01\n"
               "PrivateProfile=..\\private\\test.sha256\n";
    }
    const auto package = sampe::read_package(root);
    if (!package || !package->valid() || package->endpoint() != L"play.example.test:7777" ||
        package->profile != root.parent_path() / L"private/test.sha256" ||
        package->player != L"Example_01" || package->client() != root / L"client" ||
        package->offline() != root / L"offline" || package->check_client() || package->check_offline() ||
        !check_handoff(*package))
        return false;
    auto invalid = [&](PCWSTR key, PCWSTR value) {
        if (!WritePrivateProfileStringW(L"Session", key, value, config.c_str())) return false;
        const auto result = sampe::read_package(root);
        return result && !result->valid() && result->endpoint().empty();
    };
    for (auto host : {L"", L"play.test:1234", L"example.test -x", L"one..two", L".one",
                      L"server.", L"-h", L"bad-.test", L"host\\file", L"\"test\" -p password"})
        if (!invalid(L"Server", host)) return false;
    if (!WritePrivateProfileStringW(L"Session", L"Server", L"127.0.0.1", config.c_str())) return false;
    for (auto port : {L"0", L"65536", L"12x", L"-1"})
        if (!invalid(L"Port", port)) return false;
    if (!WritePrivateProfileStringW(L"Session", L"Port", L"65535", config.c_str())) return false;
    const auto loopback = sampe::read_package(root);
    if (!loopback || loopback->endpoint() != L"127.0.0.1:65535") return false;
    return invalid(L"PlayerName", L"bad name") &&
        WritePrivateProfileStringW(L"Session", L"PlayerName", L"Example_02", config.c_str()) &&
        invalid(L"PrivateProfile", nullptr);
}

bool check_settings(const fs::path& root, const std::wstring& name) {
    HKEY key{};
    DWORD disposition{};
    if (RegCreateKeyExW(HKEY_CURRENT_USER, name.c_str(), 0, nullptr, REG_OPTION_VOLATILE,
            KEY_QUERY_VALUE | KEY_SET_VALUE, nullptr, &key, &disposition) != ERROR_SUCCESS) return false;
    if (disposition != REG_CREATED_NEW_KEY) {
        RegCloseKey(key);
        return false;
    }
    struct Cleanup {
        HKEY key;
        PCWSTR name;
        ~Cleanup() {
            RegCloseKey(key);
            RegDeleteKeyW(HKEY_CURRENT_USER, name);
        }
    } cleanup{key, name.c_str()};

    auto read = [&](PCWSTR value) {
        wchar_t data[1024]{};
        DWORD bytes = sizeof(data);
        return RegGetValueW(key, nullptr, value, RRF_RT_REG_SZ, nullptr, data, &bytes) == ERROR_SUCCESS
            ? std::wstring(data) : std::wstring{};
    };
    constexpr wchar_t prior[] = L"C:\\Existing\\gta_sa.exe";
    constexpr wchar_t path[] = L"gta_sa_exe";
    constexpr wchar_t player[] = L"PlayerName";
    if (RegSetKeyValueW(key, nullptr, path, REG_SZ, prior, sizeof(prior)) != ERROR_SUCCESS) return false;
    const auto test_key = name.c_str();
    {
        sampe::ClientSettings session;
        if (session.apply(root, L"invalid name", test_key) ||
            session.apply(L"relative", L"Player_01", test_key) ||
            !session.apply(root, L"Player_01", test_key) ||
            read(path) != (root / L"gta_sa.exe").wstring() || read(player) != L"Player_01")
            return false;
    }
    if (read(path) != prior ||
        RegQueryValueExW(key, player, nullptr, nullptr, nullptr, nullptr) != ERROR_FILE_NOT_FOUND)
        return false;
    sampe::ClientSettings session;
    if (!session.apply(root, L"Player_02", test_key) ||
        sampe::save_player_name(L"LaterEdit", test_key) != sampe::PlayerNameResult::saved) return false;
    session.restore();
    if (read(player) != L"LaterEdit" || read(path) != prior) return false;

    // A type mismatch on the second value must roll back the first write.
    constexpr DWORD unexpected = 7;
    return RegSetKeyValueW(key, nullptr, player, REG_DWORD, &unexpected, sizeof(unexpected)) == ERROR_SUCCESS &&
        !session.apply(root, L"Player_03", test_key) && read(path) == prior;
}
} // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 1 || sampe::launcher_root().filename() == L"client") {
        return argc == 2 && std::wstring_view(argv[1]) == L"play.example.test:7777" &&
            fs::path(argv[0]) == fs::current_path() / L"samp.exe" &&
            fs::current_path() == sampe::launcher_root() ? 0 : 1;
    }
    const auto id = std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64());
    const auto root = fs::current_path() / (L"Package آزمایش " + id);
    if (!fs::create_directory(root)) return 1;
    struct Cleanup {
        const fs::path& root;
        ~Cleanup() {
            std::error_code ec;
            fs::remove(root / L"client/samp.exe", ec);
            fs::remove(root / L"client", ec);
            fs::remove(root / L"sampe.ini", ec);
            fs::remove(root, ec);
        }
    } cleanup{root};
    if (!check_config(root)) {
        std::cerr << "Package configuration validation failed\n";
        return 1;
    }
    if (!check_settings(root, L"Software\\SA-MP Enhanced Package Test " + id)) {
        std::cerr << "Client settings session failed\n";
        return 1;
    }
    return 0;
}
