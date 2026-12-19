#include "nolimits/no_limits2_extended_individual_car_setup_chunk.hpp"

#include <cstdint>

namespace nolimits {
namespace {
using engine::ChunkedFile;

constexpr std::uint32_t EXTENDED_COLOR_BITS_SHIFT = 8;

constexpr std::uint32_t EXTENDED_COLOR_BITS_MASK = 0x3;
}

std::uint32_t NoLimits2ExtendedIndividualCarSetupChunk::identifier() const {
    return chunk_identifier("INDD");
}

void NoLimits2ExtendedIndividualCarSetupChunk::write(engine::File* file) const {
    ChunkedFile::write_uint32(file, (enabled_color_bits >> EXTENDED_COLOR_BITS_SHIFT) & EXTENDED_COLOR_BITS_MASK);
    ChunkedFile::write_color(file, second_accent_color);
    ChunkedFile::write_color(file, second_wheel_color);
    ChunkedFile::write_padding(file, 0x64);
}

void NoLimits2ExtendedIndividualCarSetupChunk::read(engine::File* file) {
    enabled_color_bits = (ChunkedFile::read_uint32(file) & EXTENDED_COLOR_BITS_MASK) << EXTENDED_COLOR_BITS_SHIFT;
    second_accent_color = ChunkedFile::read_color(file);
    second_wheel_color = ChunkedFile::read_color(file);
    ChunkedFile::skip(file, 0x64);
}
}
