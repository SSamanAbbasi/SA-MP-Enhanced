#include "sampe/assets/img.hpp"
#include "sampe/assets/renderware.hpp"
#include "sampe/assets/map.hpp"
#include <vector>

#include <iostream>
#include <cstdio>
#include <fcntl.h>
#include <io.h>

int wmain(int argc, wchar_t** argv) {
    // Wide console writes and UTF-8 redirected diagnostics preserve Unicode paths.
    _setmode(_fileno(stdout), _O_U8TEXT);
    _setmode(_fileno(stderr), _O_U8TEXT);
    if (argc < 2) {
        std::wcerr << L"Usage: sampe-img-check <file.img|file.dff|file.txd|file.ide|file.ipl> [...]\n";
        return 2;
    }

    int status = 0;
    std::vector<std::filesystem::path> maps;
    for (int index = 1; index < argc; ++index) {
        const auto ext = std::filesystem::path(argv[index]).extension();
        if (!_wcsicmp(ext.c_str(), L".ide") || !_wcsicmp(ext.c_str(), L".ipl")) {
            maps.emplace_back(argv[index]);
            continue;
        }
        if (!_wcsicmp(ext.c_str(), L".dff") || !_wcsicmp(ext.c_str(), L".txd")) {
            const auto rw = sampe::assets::validate_renderware(argv[index]);
            if (rw.ok()) std::wcout << argv[index] << L": structure checked\n";
            else {
                std::wcerr << argv[index] << L": " << rw.message << L" at " << rw.offset << L'\n';
                status = 1;
            }
            continue;
        }
        const auto report = sampe::assets::validate_img(argv[index]);
        if (report.ok()) {
            std::wcout << argv[index] << L": " << report.entry_count << L" entries checked\n";
            continue;
        }
        std::wcerr << argv[index] << L": " << sampe::assets::img_error_message(report.error);
        if (report.entry) {
            std::wcerr << L" (entry " << *report.entry + 1;
            if (report.other_entry) {
                std::wcerr << L", conflicting entry " << *report.other_entry + 1;
            }
            std::wcerr << L")";
        }
        std::wcerr << L'\n';
        status = 1;
    }
    if (!maps.empty()) {
        const auto report = sampe::assets::validate_maps(maps);
        if (!report.ok()) {
            std::wcerr << report.file.wstring() << L" line " << report.line << L": " << report.message << L'\n';
            status = 1;
        } else std::wcout << report.records << L" map records checked\n";
    }
    return status;
}
