#include "engine/deflater.hpp"

#include <cstdint>
#include <memory>
#include <new>

namespace engine {
namespace {

std::int32_t zlib_strategy(DeflateStrategy strategy) {
    if (strategy == DeflateStrategy::run_length) {
        return Z_RLE;
    }
    return strategy == DeflateStrategy::filtered ? Z_FILTERED : Z_DEFAULT_STRATEGY;
}
}

Deflater::Deflater() : state(std::make_unique<DeflaterStream>()) {}

Deflater::~Deflater() {
    if (state->active) {
        deflateEnd(&state->stream);
    }
}

std::int32_t Deflater::initialize(std::int32_t level, DeflateStrategy strategy) {
    auto* current = state.get();
    auto const limited = level < 9 ? level : 9;
    auto const clamped = limited > 0 ? limited : 0;
    if (current->active) {
        if (clamped == current->level && current->strategy == strategy) {
            return deflateReset(&current->stream);
        }
        deflateEnd(&current->stream);
        current->active = false;
    }
    current->stream.zalloc = nullptr;
    current->stream.zfree = nullptr;
    current->stream.opaque = nullptr;
    auto const result = deflateInit2_(&current->stream, clamped, Z_DEFLATED, 15, 8, zlib_strategy(strategy), "1.2.12",
                                      static_cast<int>(sizeof(z_stream)));
    current->level = clamped;
    current->strategy = strategy;
    current->active = true;
    return result;
}

void Deflater::set_input(std::uint32_t input_size, std::uint8_t const* input) {
    state->stream.avail_in = input_size;
    state->stream.next_in = const_cast<std::uint8_t*>(input);
}

void Deflater::set_output(std::uint32_t output_size, std::uint8_t* output) {
    state->stream.avail_out = output_size;
    state->stream.next_out = output;
}

std::int32_t Deflater::deflate(bool finish) {
    return ::deflate(&state->stream, finish ? Z_FINISH : Z_NO_FLUSH);
}

bool Deflater::needs_input() const {
    return state->stream.avail_in == 0;
}

bool Deflater::output_full() const {
    return state->stream.avail_out == 0;
}

std::uint64_t Deflater::total_out() const {
    return state->stream.total_out;
}
}
