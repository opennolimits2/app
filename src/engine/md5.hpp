#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
inline constexpr std::size_t MD5_BLOCK_SIZE = 64;
inline constexpr std::size_t MD5_DIGEST_SIZE = 16;

using Md5Digest = std::array<std::uint8_t, MD5_DIGEST_SIZE>;

struct Md5State {
    std::array<std::uint32_t, 2> count;
    std::array<std::uint32_t, 4> abcd;
    std::array<std::uint8_t, MD5_BLOCK_SIZE> buffer;
    void initialize();
    void append(std::uint8_t const* data, std::int32_t size);
    void process(std::uint8_t const* block);
    void finish(Md5Digest* digest);

private:
    static std::uint32_t round_function(std::size_t step, std::uint32_t b, std::uint32_t c, std::uint32_t d);
    static std::size_t word_index(std::size_t step);
};
}
