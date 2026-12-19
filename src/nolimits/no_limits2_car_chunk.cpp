#include "nolimits/no_limits2_car_chunk.hpp"

#include "nolimits/no_limits2_individual_car_setup_chunk.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2CarChunk::identifier() const {
    return chunk_identifier("CAR ");
}

void NoLimits2CarChunk::write(File* file) const {
    ChunkedFile::write_uint32(file, car_index);
    ChunkedFile::write_padding(file, 0x20);
}

void NoLimits2CarChunk::read(File* file) {
    car_index = ChunkedFile::read_uint32(file);
    ChunkedFile::skip(file, 0x20);
}

ChunkedFileChunk* NoLimits2CarChunk::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner*) const {
    return indexed_sub_chunk({individual_car_setup.get()}, index);
}

ChunkedFileChunk* NoLimits2CarChunk::create_sub_chunk(File*, std::uint32_t sub_identifier, std::uint32_t, ChunkedFileChunkOwner*) {
    if (sub_identifier != chunk_identifier("INDC")) {
        return nullptr;
    }
    return install_new_chunk<NoLimits2IndividualCarSetupChunk>(individual_car_setup);
}
}
