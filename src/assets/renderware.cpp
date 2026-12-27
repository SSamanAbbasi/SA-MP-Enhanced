#include "sampe/assets/renderware.hpp"
#include <cstring>
#include <fstream>
#include <vector>

namespace sampe::assets {
namespace {
using Bytes = std::span<const std::uint8_t>;
using Error = RenderWareError;
constexpr size_t limit = 128u << 20;

std::uint32_t word(Bytes bytes, size_t offset = 0) {
    std::uint32_t value;
    std::memcpy(&value, bytes.data() + offset, sizeof(value));
    return value;
}

struct Reader {
    Bytes file;
    RenderWareReport report{};

    bool fail(Error code, Bytes at, const wchar_t* message) {
        report = {code, static_cast<size_t>(at.data() - file.data()), message};
        return false;
    }

    bool take(Bytes& stream, unsigned expected, Bytes& body) {
        if (stream.size() < 12) return fail(Error::truncated, stream, L"Incomplete chunk header");
        if (word(stream) != expected) return fail(Error::invalid_chunk, stream, L"Unexpected chunk type");
        const auto size = word(stream, 4);
        if (size > stream.size() - 12) return fail(Error::truncated, stream, L"Chunk exceeds parent");
        body = stream.subspan(12, size);
        stream = stream.subspan(12 + size);
        return true;
    }

    bool extensions(Bytes stream) {
        while (!stream.empty()) {
            Bytes plugins;
            if (!take(stream, 3, plugins)) return false;
            while (!plugins.empty()) {
                Bytes opaque;
                if (plugins.size() < 12) return fail(Error::truncated, plugins, L"Incomplete plugin");
                if (!take(plugins, word(plugins), opaque)) return false;
            }
        }
        return true;
    }

    bool clump(Bytes stream, Bytes header) {
        if (header.size() != 12) return fail(Error::unsupported_format, header, L"Expected SA clump header");
        Bytes frames, data;
        if (!take(stream, 14, frames) || !take(frames, 1, data)) return false;
        if (data.size() < 4 || data.size() - 4 != 56ull * word(data))
            return fail(Error::invalid_frame, data, L"Frame count exceeds or disagrees with table");
        const auto count = word(data);
        for (unsigned i = 0; i < count; ++i) {
            const auto parent = word(data, 4 + 56 * i + 48);
            if (parent != UINT32_MAX && parent >= i)
                return fail(Error::invalid_frame, data.subspan(4 + 56 * i), L"Expected earlier parent or root");
        }
        if (!extensions(frames)) return false;
        Bytes geometries;
        if (!take(stream, 26, geometries) || !take(geometries, 1, data)) return false;
        if (data.size() != 4) return fail(Error::invalid_geometry, data, L"Missing geometry count");
        const auto total = word(data);
        for (unsigned i = 0; i < total; ++i) {
            Bytes geometry;
            if (!take(geometries, 15, geometry) || !take(geometry, 1, data)) return false;
            if (data.size() < 16) return fail(Error::invalid_geometry, data, L"Short geometry header");
            Bytes materials;
            if (!take(geometry, 8, materials) || !extensions(geometry)) return false;
        }
        if (!geometries.empty()) return fail(Error::invalid_geometry, geometries, L"Unexpected geometry");
        for (unsigned i = 0; i < word(header); ++i) {
            Bytes atomic;
            if (!take(stream, 20, atomic) || !take(atomic, 1, data)) return false;
            if (data.size() != 16 || word(data) >= count || word(data, 4) >= total)
                return fail(Error::invalid_atomic, data, L"Invalid frame or geometry reference");
            if (!extensions(atomic)) return false;
        }
        if (word(header, 4) || word(header, 8))
            return fail(Error::unsupported_format, header, L"Lights and cameras unsupported");
        return extensions(stream);
    }

    bool dictionary(Bytes stream, Bytes header) {
        if (header.size() != 4) return fail(Error::invalid_chunk, header, L"Missing dictionary count");
        const auto count = word(header) & 65535;
        for (unsigned i = 0; i < count; ++i) {
            Bytes texture, data;
            if (!take(stream, 21, texture) || !take(texture, 1, data)) return false;
            if (data.size() < 88 || (word(data) != 8 && word(data) != 9))
                return fail(Error::unsupported_format, data, L"Expected D3D8/9 texture header");
            const auto width = word(data, 80) & 65535;
            const auto height = word(data, 80) >> 16;
            if (!width || !height) return fail(Error::invalid_dimensions, data, L"Zero texture dimension");
            unsigned levels = 0;
            for (auto extent = width | height; extent; extent >>= 1) ++levels;
            const auto mipCount = data[85];
            if (!mipCount || mipCount > levels)
                return fail(Error::invalid_mip, data, L"Invalid mip count");
            const auto format = word(data, 72);
            const unsigned palette = format & 0x2000 ? 1024 : format & 0x4000 ? 128 : 0;
            if (data.size() < 88 + palette) return fail(Error::truncated, data, L"Incomplete palette");
            data = data.subspan(88 + palette);
            for (unsigned mip = 0; mip < mipCount; ++mip) {
                if (data.size() < 4 || !word(data) || word(data) > data.size() - 4)
                    return fail(Error::invalid_mip, data, L"Missing or oversized mip payload");
                data = data.subspan(4 + word(data));
            }
            if (!data.empty()) return fail(Error::invalid_mip, data, L"Unexpected mip data");
            if (!extensions(texture)) return false;
        }
        return extensions(stream);
    }

    RenderWareReport parse(bool dff) {
        if (file.size() > limit) return {Error::resource_limit, 0, L"128 MiB limit"};
        if (file.empty()) return {Error::truncated, 0, L"Empty file"};
        Bytes stream = file, body, header;
        if (!take(stream, dff ? 16 : 22, body) || !take(body, 1, header)) return report;
        if (!stream.empty()) return {Error::invalid_chunk, file.size() - stream.size(), L"Trailing data"};
        if (dff) clump(body, header);
        else dictionary(body, header);
        return report;
    }
};
}

RenderWareReport validate_dff(Bytes data) { return Reader{data}.parse(true); }
RenderWareReport validate_txd(Bytes data) { return Reader{data}.parse(false); }

RenderWareReport validate_renderware(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) return {Error::open_failed, 0, L"Cannot open file"};
    const auto length = static_cast<std::streamoff>(input.tellg());
    if (length < 0 || length > limit) return {Error::resource_limit, 0, L"Invalid size or over 128 MiB"};
    std::vector<std::uint8_t> data(static_cast<size_t>(length));
    input.seekg(0);
    if (length && !input.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(length)))
        return {Error::read_failed, 0, L"Cannot read file"};
    return _wcsicmp(path.extension().c_str(), L".dff") == 0 ? validate_dff(data) : validate_txd(data);
}
}
