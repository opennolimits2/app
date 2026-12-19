#include "nolimits/no_limits2_train_chunk.hpp"

#include "nolimits/no_limits2_car_chunk.hpp"
#include "nolimits/no_limits2_individual_car_setup_chunk.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2TrainChunk::identifier() const {
    return chunk_identifier("TRAI");
}

void NoLimits2TrainChunk::write(File* file) const {
    ChunkedFile::write_unicode_string(file, name);
    ChunkedFile::write_uint32(file, car_count);
    ChunkedFile::write_uint32(file, 0);
    ChunkedFile::write_bool(file, backwards);
    ChunkedFile::write_bool(file, removed);
    ChunkedFile::write_padding(file, 0x1f);
}

void NoLimits2TrainChunk::read(File* file) {
    ChunkedFile::read_unicode_string(file, name);
    car_count = ChunkedFile::read_uint32(file);
    ChunkedFile::read_uint32(file);
    backwards = ChunkedFile::read_bool(file);
    removed = ChunkedFile::read_bool(file);
    ChunkedFile::skip(file, 0x1f);
}

ChunkedFileChunk* NoLimits2TrainChunk::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner*) const {
    auto const count = checked_count(car_chunks.size(), MAXIMUM_TABLE_ENTRY_COUNT);
    if (index < count) {
        return car_chunks[index].get();
    }
    return indexed_sub_chunk({individual_car_setup.get()}, index - count);
}

ChunkedFileChunk* NoLimits2TrainChunk::create_sub_chunk(File*, std::uint32_t sub_identifier, std::uint32_t, ChunkedFileChunkOwner*) {
    switch (sub_identifier) {
    case chunk_identifier("CAR "):
        return append_new_chunk<NoLimits2CarChunk>(car_chunks);
    case chunk_identifier("INDC"):
        return install_new_chunk<NoLimits2IndividualCarSetupChunk>(individual_car_setup);
    default:
        return nullptr;
    }
}
}
