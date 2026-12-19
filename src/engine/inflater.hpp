#pragma once

#include <zlib.h>

#include <cstdint>

namespace engine {

struct Inflater {
    z_stream stream = {};
    bool active = false;

    Inflater() = default;
    ~Inflater();
    Inflater(Inflater const&) = delete;
    Inflater& operator=(Inflater const&) = delete;
    bool initialize(std::uint32_t output_size, std::uint8_t* output);
    std::int32_t inflate(std::uint32_t input_size, std::uint8_t const* input);
    void end();
};

}
