#include "sampe/preflight.hpp"
#include <windows.h>
#include <fstream>
#include <iostream>

int wmain(int argc, wchar_t** argv) {
    if (argc == 2) {
        const auto result = sampe::launch_preflight(argv[1]);
        std::wcout << result.message << L'\n';
        return result.allowed ? 0 : 1;
    }
    namespace fs = std::filesystem;
    const auto dir = fs::current_path() / (L"preflight-آزمایش-" + std::to_wstring(GetCurrentProcessId()));
    if (!fs::create_directory(dir)) return 1;
    struct Cleanup {
        fs::path path;
        ~Cleanup() { std::error_code ec; fs::remove_all(path, ec); }
    } cleanup{dir};
    const auto profile = dir / "test.sha256";
    if (sampe::check_resources(dir, {}).allowed) return 2;
    for (const auto name : {"data/gta.dat", "models/gta3.img", "models/gta_int.img",
            "models/player.img", "anim/anim.img", "samp.saa", "SAMP/SAMP.img", "SAMP/SAMPCOL.img",
            "gta_sa.exe", "samp.dll", "samp.exe"}) {
        fs::create_directories((dir / name).parent_path());
        std::ofstream(dir / name) << "abc";
    }
    if (!sampe::check_resources(dir, {}).allowed || sampe::check_resources(dir, profile).allowed) return 3;
    const std::string line = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\n";
    std::ofstream(profile, std::ios::binary) << line << line << line;
    if (!SetEnvironmentVariableW(L"SAMPE_LOCAL_PROFILE", profile.c_str()) ||
        !sampe::launch_preflight(dir).allowed) return 4;
    for (const auto name : {"gta_sa.exe", "samp.dll", "samp.exe"}) {
        std::ofstream(dir / name) << "abd";
        if (sampe::launch_preflight(dir).allowed) return 5;
        std::ofstream(dir / name) << "abc";
    }
    std::ofstream(profile, std::ios::app) << "x";
    if (sampe::launch_preflight(dir).allowed) return 6;
    fs::resize_file(dir / "samp.saa", 0);
    return sampe::check_resources(dir, {}).allowed ? 7 : 0;
}
