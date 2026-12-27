#include "sampe/assets/img.hpp"

#include <iostream>

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) {
        std::wcerr << L"Usage: sampe-img-check <archive.img> [archive.img ...]\n";
        return 2;
    }

    int status = 0;
    for (int index = 1; index < argc; ++index) {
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
    return status;
}
