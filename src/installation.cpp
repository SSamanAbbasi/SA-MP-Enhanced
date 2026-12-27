#include "sampe/installation.hpp"

#include <windows.h>

#include <fstream>

namespace sampe {

BinaryStatus inspect_binary(const std::filesystem::path& path, bool require_dll) {
    std::error_code error;
    const auto type = std::filesystem::status(path, error).type();
    if (type == std::filesystem::file_type::not_found) {
        return BinaryStatus::missing;
    }
    if (error || type != std::filesystem::file_type::regular) {
        return BinaryStatus::unreadable;
    }

    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return BinaryStatus::unreadable;
    }

    IMAGE_DOS_HEADER dos{};
    if (!input.read(reinterpret_cast<char*>(&dos), sizeof(dos)) ||
        dos.e_magic != IMAGE_DOS_SIGNATURE ||
        dos.e_lfanew < static_cast<LONG>(sizeof(dos))) {
        return BinaryStatus::unsupported;
    }

    IMAGE_NT_HEADERS32 header{};
    input.seekg(dos.e_lfanew);
    if (!input.read(reinterpret_cast<char*>(&header), sizeof(header)) ||
        header.Signature != IMAGE_NT_SIGNATURE ||
        header.FileHeader.Machine != IMAGE_FILE_MACHINE_I386 ||
        header.FileHeader.SizeOfOptionalHeader < sizeof(IMAGE_OPTIONAL_HEADER32) ||
        header.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC ||
        !(header.FileHeader.Characteristics & IMAGE_FILE_EXECUTABLE_IMAGE) ||
        ((header.FileHeader.Characteristics & IMAGE_FILE_DLL) != 0) != require_dll) {
        return BinaryStatus::unsupported;
    }
    return BinaryStatus::x86_candidate;
}

std::array<BinaryResult, 3> inspect_installation(const std::filesystem::path& directory) {
    return {{
        {L"gta_sa.exe", inspect_binary(directory / L"gta_sa.exe", false)},
        {L"samp.dll", inspect_binary(directory / L"samp.dll", true)},
        {L"samp.exe", inspect_binary(directory / L"samp.exe", false)},
    }};
}

std::wstring_view status_text(BinaryStatus status) {
    switch (status) {
    case BinaryStatus::missing: return L"Missing";
    case BinaryStatus::unreadable: return L"Cannot read file";
    case BinaryStatus::unsupported: return L"Invalid or unsupported PE32 header";
    case BinaryStatus::x86_candidate: return L"x86 PE32 header detected; origin unverified";
    }
    return L"Unknown";
}

} // namespace sampe
