#include "sampe/bundled_runtime.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

#define CHECK(test) do { if (!(test)) { std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #test); return 1; } } while (false)

namespace {
namespace fs = std::filesystem;
std::vector<char> read_bytes(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}
}

int wmain(int argc, wchar_t** argv) {
    CHECK(argc == 3);
    const auto dir = fs::current_path() / (L"bundle-آزمایش " + std::to_wstring(GetCurrentProcessId()));
    CHECK(fs::create_directory(dir));
    struct Cleanup {
        fs::path root;
        ~Cleanup() { std::error_code ec; fs::remove_all(root, ec); }
    } cleanup{dir};
    const auto exe = dir / L"sampe.exe";
    const auto file = dir / L"scripts" / L"sampe-runtime.asi";
    CHECK(fs::copy_file(argv[1], exe));
    const auto expected = read_bytes(argv[2]);
    CHECK(!expected.empty());
    const auto image = LoadLibraryExW(exe.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    CHECK(image && sampe::runtime_available(image));
    CHECK(!sampe::runtime_available()); // The test executable contains no bundled ASI.
    CHECK(FindResourceW(image, MAKEINTRESOURCEW(203), RT_RCDATA));
    sampe::RuntimeFile session;
    CHECK(!session.prepare(dir, image)); // Missing scripts directory.
    CHECK(fs::create_directory(file.parent_path()));
    CHECK(session.prepare(dir, image));
    CHECK(read_bytes(file) == expected);
    sampe::RuntimeFile concurrent;
    CHECK(!concurrent.prepare(dir, image));
    CHECK(!std::ofstream(file, std::ios::binary | std::ios::trunc));
    CHECK(session.release() && !fs::exists(file));
    CHECK(session.release());
    {
        sampe::RuntimeFile scoped;
        CHECK(scoped.prepare(dir, image));
    }
    CHECK(!fs::exists(file));
    std::ofstream(file, std::ios::binary) << "owner";
    CHECK(!session.prepare(dir, image) && session.release());
    CHECK(read_bytes(file) == std::vector<char>({'o','w','n','e','r'}));
    CHECK(FreeLibrary(image));

    // Damage an embedded byte in a disposable copy. The launcher must refuse it.
    auto bytes = read_bytes(exe);
    const auto pos = std::search(bytes.begin(), bytes.end(), expected.begin(), expected.end());
    CHECK(pos != bytes.end());
    *pos ^= 1;
    const auto damaged = dir / L"damaged.exe";
    std::ofstream(damaged, std::ios::binary).write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    const auto corrupt = LoadLibraryExW(damaged.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    CHECK(corrupt && !sampe::runtime_available(corrupt));
    CHECK(FreeLibrary(corrupt));
    return 0;
}
