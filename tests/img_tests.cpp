#include "sampe/assets/img.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using sampe::assets::ImgError;
using sampe::assets::validate_img;

constexpr std::size_t sector_bytes = 2048;
constexpr std::size_t header_bytes = 8;
constexpr std::size_t entry_bytes = 32;

class FixtureFile {
public:
    FixtureFile() {
        const auto ticks = std::chrono::steady_clock::now().time_since_epoch().count();
        const auto candidate = std::filesystem::current_path() / ("img-fixtures-" + std::to_string(ticks));
        if (!std::filesystem::create_directory(candidate)) {
            throw std::runtime_error("Could not create fixture directory");
        }
        directory_ = candidate;
        file_ = directory_ / L"archive-\u0622\u0632\u0645\u0648\u0646.img";
    }

    ~FixtureFile() {
        std::error_code error;
        std::filesystem::remove(file_, error);
        std::filesystem::remove(directory_, error);
    }

    [[nodiscard]] const std::filesystem::path& path() const { return file_; }

    void write(const std::vector<char>& data) const {
        std::ofstream output(file_, std::ios::binary | std::ios::trunc);
        output.write(data.data(), static_cast<std::streamsize>(data.size()));
        output.close();
        if (!output) {
            throw std::runtime_error("Could not write fixture");
        }
    }

private:
    std::filesystem::path directory_;
    std::filesystem::path file_;
};

void put_le(std::vector<char>& bytes, std::size_t offset, std::uint32_t value, std::size_t length) {
    for (std::size_t i = 0; i < length; ++i) {
        bytes.at(offset + i) = static_cast<char>(value & 0xFF);
        value >>= 8;
    }
}

void put_name(std::vector<char>& bytes, std::size_t index, std::string_view name) {
    auto* const start = bytes.data() + header_bytes + index * entry_bytes + 8;
    std::fill_n(start, 24, '\0');
    std::ranges::copy(name, start);
}

std::vector<char> valid_archive() {
    std::vector<char> bytes(3 * sector_bytes);
    std::ranges::copy(std::string_view{"VER2"}, bytes.begin());
    put_le(bytes, 4, 2, 4);
    // Archive data may have a different ordering from the directory.
    put_le(bytes, header_bytes, 2, 4);
    put_le(bytes, header_bytes + 4, 1, 2);
    put_name(bytes, 0, "one.dff");
    put_le(bytes, header_bytes + entry_bytes, 1, 4);
    // A nonzero on-disk extent governs bounds separately from streaming size.
    put_le(bytes, header_bytes + entry_bytes + 4, 2, 2);
    put_le(bytes, header_bytes + entry_bytes + 6, 1, 2);
    put_name(bytes, 1, "two.txd");
    return bytes;
}

bool expect(const FixtureFile& fixture, const std::vector<char>& bytes, ImgError expected,
            std::string_view label) {
    fixture.write(bytes);
    const auto report = validate_img(fixture.path());
    if (report.error == expected && report.ok() == (expected == ImgError::none)) {
        return true;
    }
    std::cerr << label << ": expected error " << static_cast<int>(expected) << ", got "
              << static_cast<int>(report.error) << '\n';
    return false;
}

} // namespace

int main() {
    try {
        const FixtureFile fixture;
        bool passed = validate_img(fixture.path()).error == ImgError::open_failed;

        const auto valid = valid_archive();
        passed &= expect(fixture, valid, ImgError::none, "valid archive with Unicode path");
        passed &= validate_img(fixture.path()).entry_count == 2;
        passed &= expect(fixture, {valid.begin(), valid.begin() + 7},
                         ImgError::truncated_header, "short header");
        passed &= expect(fixture, {valid.begin(), valid.begin() + header_bytes + entry_bytes},
                         ImgError::truncated_directory, "short directory");

        auto modified = valid;
        modified[3] = '3';
        passed &= expect(fixture, modified, ImgError::unsupported_version, "unsupported format");

        modified = valid;
        put_le(modified, 4, 0xFFFFFFFF, 4);
        passed &= expect(fixture, modified, ImgError::entry_limit, "bounded directory count");

        modified = valid;
        put_le(modified, header_bytes, 0xFFFFFFFF, 4);
        passed &= expect(fixture, modified, ImgError::extent_out_of_bounds, "offset after EOF");
        passed &= validate_img(fixture.path()).entry == 0u;
        put_le(modified, header_bytes, 0, 4);
        passed &= expect(fixture, modified, ImgError::extent_out_of_bounds, "directory overlap");

        modified = valid;
        modified.pop_back();
        passed &= expect(fixture, modified, ImgError::extent_out_of_bounds, "incomplete last sector");

        modified = valid;
        put_le(modified, header_bytes + 4, 0, 2);
        passed &= expect(fixture, modified, ImgError::empty_extent, "zero allocation");

        modified = valid;
        put_le(modified, header_bytes + entry_bytes + 6, 2, 2);
        passed &= expect(fixture, modified, ImgError::overlapping_extents, "intersecting extents");
        const auto overlap = validate_img(fixture.path());
        passed &= overlap.entry == 1u && overlap.other_entry == 0u;

        modified = valid;
        put_name(modified, 1, "ONE.DFF");
        passed &= expect(fixture, modified, ImgError::duplicate_name, "case-insensitive duplicate names");
        put_name(modified, 1, "dir/file.dff");
        passed &= expect(fixture, modified, ImgError::invalid_name, "filename with separator");
        put_name(modified, 1, "abcdefghijklmnopqrstuvwx");
        passed &= expect(fixture, modified, ImgError::invalid_name, "unterminated name");
        if (!passed) {
            std::cerr << "One or more IMG fixture checks failed.\n";
        }
        return passed ? 0 : 1;
    } catch (const std::exception& exception) {
        std::cerr << exception.what() << '\n';
        return 1;
    }
}
