#include "sampe/assets/renderware.hpp"
#include <vector>

using Bytes = std::vector<std::uint8_t>;
Bytes join(Bytes a, const Bytes& b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}
Bytes chunk(unsigned type, const Bytes& data) {
    Bytes header(12);
    header[0] = static_cast<std::uint8_t>(type);
    header[4] = static_cast<std::uint8_t>(data.size());
    header[5] = static_cast<std::uint8_t>(data.size() >> 8);
    return join(header, data);
}
Bytes model(unsigned parent) {
    Bytes frames(60);
    frames[0] = 1;
    for (unsigned i = 52; i < 56; ++i) frames[i] = static_cast<std::uint8_t>(parent);
    return chunk(16, join(join(chunk(1, Bytes(12)), chunk(14, chunk(1, frames))),
        chunk(26, chunk(1, Bytes(4)))));
}
Bytes dictionary(unsigned width, unsigned levels, unsigned size) {
    Bytes raster(96);
    raster[0] = 9;
    raster[80] = static_cast<std::uint8_t>(width);
    raster[82] = 1;
    raster[85] = static_cast<std::uint8_t>(levels);
    raster[88] = static_cast<std::uint8_t>(size);
    return chunk(22, join(chunk(1, {1,0,0,0}), chunk(21, chunk(1, raster))));
}
int main() {
    using namespace sampe::assets;
    auto dff = model(255);
    if (!validate_dff(dff).ok() || validate_dff(model(0)).error != RenderWareError::invalid_frame) return 1;
    for (size_t n = 0; n < dff.size(); ++n)
        if (validate_dff(std::span(dff).first(n)).ok()) return 2;
    dff[43] = 255;
    if (validate_dff(dff).ok()) return 3;
    auto txd = dictionary(1,1,4);
    if (!validate_txd(txd).ok() || validate_dff(txd).ok()) return 4;
    if (validate_txd(dictionary(0,1,4)).ok() || validate_txd(dictionary(1,2,4)).ok() ||
        validate_txd(dictionary(1,1,5)).ok()) return 5;
    txd.push_back(1);
    return validate_txd(txd).ok() ? 6 : 0;
}
