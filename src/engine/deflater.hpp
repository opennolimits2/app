#pragma once

#include <zlib.h>

#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
enum class DeflateStrategy : std::uint8_t {
    default_strategy = 0,
    run_length = 1,
    filtered = 2,
};

struct DeflaterStream {
    z_stream stream;
    std::int32_t level;
    bool active;
    DeflateStrategy strategy;
};

struct Deflater {
    std::unique_ptr<DeflaterStream> state;

    Deflater();
    Deflater(Deflater const&) = delete;
    Deflater& operator=(Deflater const&) = delete;
    ~Deflater();
    std::int32_t initialize(std::int32_t level, DeflateStrategy strategy);
    void set_input(std::uint32_t input_size, std::uint8_t const* input);
    void set_output(std::uint32_t output_size, std::uint8_t* output);
    std::int32_t deflate(bool finish);
    bool needs_input() const;
    bool output_full() const;
    std::uint64_t total_out() const;
};
}
