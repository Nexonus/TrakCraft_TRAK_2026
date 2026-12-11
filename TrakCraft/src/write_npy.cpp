#include <fstream>
#include <string>
#include <cstdint>
#include <stdexcept>
// The whole point of this is essentially leading a small experiment if we can optimize terrain generation with a CNN.
// But it also gives us a quick visualization of how terrain forms without launching the game million times.

inline void writeNpyFloat3D(const std::string& path, const float* data, int channels, int rows, int cols) {
    std::string dict = "{'descr': '<f4', 'fortran_order': False, 'shape': (" + std::to_string(channels) + ", " + std::to_string(rows) + ", " + std::to_string(cols) + "), }";

    constexpr size_t preamble = 10;
    size_t unpadded = preamble + dict.size() + 1;
    size_t padded = ((unpadded + 63) / 64) * 64;
    dict.append(padded - unpadded, ' ');
    dict.push_back('\n');

    uint16_t headerLen = static_cast<uint16_t>(dict.size());
    unsigned char magic[8] = { 0x93, 'N', 'U', 'M', 'P', 'Y', 0x01, 0x00 };

    std::ofstream out(path, std::ios::binary);
    if (!out) {
        throw std::runtime_error("Cannot open .npy file for writing: " + path);
    }

    out.write(reinterpret_cast<const char*>(magic), sizeof(magic));
    out.write(reinterpret_cast<const char*>(&headerLen), sizeof(headerLen));
    out.write(dict.data(), dict.size());

    size_t totalFloats = static_cast<size_t>(channels) * rows * cols;
    out.write(reinterpret_cast<const char*>(data), totalFloats * sizeof(float));
}