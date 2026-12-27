#include "sampe/installation.hpp"

#include <windows.h>

#include <algorithm>
#include <fstream>
#include <iostream>

namespace {
void write_pe(const std::filesystem::path& path, WORD machine, bool dll,
    std::string_view section_name = ".text", bool managed = false) {
    IMAGE_DOS_HEADER dos{};
    dos.e_magic = IMAGE_DOS_SIGNATURE;
    dos.e_lfanew = sizeof(dos);
    IMAGE_NT_HEADERS32 nt{};
    nt.Signature = IMAGE_NT_SIGNATURE;
    nt.FileHeader.Machine = machine;
    nt.FileHeader.NumberOfSections = 1;
    nt.FileHeader.SizeOfOptionalHeader = sizeof(nt.OptionalHeader);
    nt.FileHeader.Characteristics = IMAGE_FILE_EXECUTABLE_IMAGE;
    if (dll) {
        nt.FileHeader.Characteristics |= IMAGE_FILE_DLL;
    }
    nt.OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR32_MAGIC;
    nt.OptionalHeader.NumberOfRvaAndSizes = IMAGE_NUMBEROF_DIRECTORY_ENTRIES;
    if (managed) {
        nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR] = {0x1000, 72};
    }
    IMAGE_SECTION_HEADER section{};
    std::ranges::copy(section_name, section.Name);
    std::ofstream out(path, std::ios::binary);
    out.exceptions(std::ios::failbit | std::ios::badbit);
    out.write(reinterpret_cast<const char*>(&dos), sizeof(dos));
    out.write(reinterpret_cast<const char*>(&nt), sizeof(nt));
    out.write(reinterpret_cast<const char*>(&section), sizeof(section));
    out.close();
}
}

int main() {
    using sampe::BinaryStatus;
    const auto dir = std::filesystem::current_path() /
        (L"installation-fixture-" + std::to_wstring(GetCurrentProcessId()) + L"-آزمایش");
    if (!std::filesystem::create_directory(dir)) {
        return 1;
    }
    struct Cleanup {
        const std::filesystem::path& dir;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(dir, error);
        }
    } cleanup{dir};

    write_pe(dir / L"gta_sa.exe", IMAGE_FILE_MACHINE_I386, false);
    write_pe(dir / L"samp.dll", IMAGE_FILE_MACHINE_I386, false);
    const auto results = sampe::inspect_installation(dir);
    if (results[0].status != BinaryStatus::x86_candidate ||
        results[1].status != BinaryStatus::unsupported ||
        results[2].status != BinaryStatus::missing) {
        std::cerr << "Installation report did not distinguish candidate, wrong role, and missing.\n";
        return 1;
    }
    write_pe(dir / L"samp.dll", IMAGE_FILE_MACHINE_I386, true);
    write_pe(dir / L"samp.exe", IMAGE_FILE_MACHINE_AMD64, false);
    if (sampe::inspect_binary(dir / L"samp.dll", true) != BinaryStatus::x86_candidate ||
        sampe::inspect_binary(dir / L"samp.exe", false) != BinaryStatus::unsupported) {
        return 1;
    }
    write_pe(dir / L"samp.dll", IMAGE_FILE_MACHINE_I386, true, ".text", true);
    if (sampe::inspect_binary(dir / L"samp.dll", true) != BinaryStatus::unsupported) {
        std::cerr << "A CLR image passed the native game-module check.\n";
        return 1;
    }
    write_pe(dir / L"gta_sa.exe", IMAGE_FILE_MACHINE_I386, false, ".HOODLUM");
    if (sampe::inspect_installation(dir)[0].status != BinaryStatus::known_modified) {
        std::cerr << "Installation report accepted a known modified executable.\n";
        return 1;
    }
    const auto gta_path = dir / L"gta_sa.exe";
    std::filesystem::resize_file(gta_path, std::filesystem::file_size(gta_path) - 1);
    if (sampe::inspect_binary(gta_path, false) != BinaryStatus::unsupported) {
        std::cerr << "Installation report accepted a truncated section table.\n";
        return 1;
    }
    std::ofstream(dir / L"samp.exe", std::ios::binary | std::ios::trunc) << "MZ";
    return sampe::inspect_binary(dir / L"samp.exe", false) == BinaryStatus::unsupported ? 0 : 1;
}
