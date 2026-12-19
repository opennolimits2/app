#include "engine/inflater.hpp"

#include <cstdint>

namespace engine {

Inflater::~Inflater() {
    end();
}

bool Inflater::initialize(std::uint32_t output_size, std::uint8_t* output) {
    if (active) {
        return false;
    }
    stream.next_in = nullptr;
    stream.avail_in = 0;
    stream.zalloc = nullptr;
    stream.zfree = nullptr;
    stream.opaque = nullptr;
    stream.avail_out = output_size;
    stream.next_out = output;
    if (inflateInit_(&stream, "1.2.12", static_cast<int>(sizeof(z_stream))) != Z_OK) {
        return false;
    }
    active = true;
    return true;
}

std::int32_t Inflater::inflate(std::uint32_t input_size, std::uint8_t const* input) {
    if (!active) {
        return Z_STREAM_ERROR;
    }
    stream.avail_in = input_size;
    stream.next_in = const_cast<std::uint8_t*>(input);
    return ::inflate(&stream, Z_SYNC_FLUSH);
}

void Inflater::end() {
    if (!active) {
        return;
    }
    active = false;
    inflateEnd(&stream);
}
}
