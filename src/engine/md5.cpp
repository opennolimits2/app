#include "engine/md5.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace engine {

namespace {

constexpr std::size_t MD5_LENGTH_SIZE = 8;

constexpr std::array<std::uint8_t, MD5_BLOCK_SIZE> MD5_PADDING = {0x80};

constexpr std::array<std::uint32_t, 64> MD5_SINE_TABLE = {
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1,
    0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821, 0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453,
    0xd8a1e681, 0xe7d3fbc8, 0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a, 0xfffa3942,
    0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05,
    0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665, 0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d,
    0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391,
};

constexpr std::array<std::int32_t, 64> MD5_ROTATIONS = {
    7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20,
    4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21,
};

}

std::uint32_t Md5State::round_function(std::size_t step, std::uint32_t b, std::uint32_t c, std::uint32_t d) {
    if (step < 16) {
        return (b & c) | (~b & d);
    }
    if (step < 32) {
        return (b & d) | (c & ~d);
    }
    if (step < 48) {
        return b ^ c ^ d;
    }
    return c ^ (b | ~d);
}

std::size_t Md5State::word_index(std::size_t step) {
    if (step < 16) {
        return step;
    }
    if (step < 32) {
        return (1 + 5 * step) % 16;
    }
    if (step < 48) {
        return (5 + 3 * step) % 16;
    }
    return (7 * step) % 16;
}

void Md5State::initialize() {
    count = {0, 0};
    abcd = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
}

void Md5State::append(std::uint8_t const* data, std::int32_t size) {
    if (size <= 0) {
        return;
    }
    auto const* position = data;
    auto left = size;
    auto const offset = static_cast<std::int32_t>((count[0] >> 3) & 63);
    auto const bits = static_cast<std::uint32_t>(size) << 3;
    count[1] += static_cast<std::uint32_t>(size) >> 29;
    count[0] += bits;
    if (count[0] < bits) {
        ++count[1];
    }
    auto const block_size = static_cast<std::int32_t>(MD5_BLOCK_SIZE);
    if (offset != 0) {
        auto const copy = offset + size > block_size ? block_size - offset : size;
        std::memcpy(buffer.data() + offset, position, static_cast<std::size_t>(copy));
        if (offset + copy < block_size) {
            return;
        }
        position += copy;
        left -= copy;
        process(buffer.data());
    }
    for (; left >= block_size; position += block_size, left -= block_size) {
        process(position);
    }
    if (left != 0) {
        std::memcpy(buffer.data(), position, static_cast<std::size_t>(left));
    }
}

void Md5State::process(std::uint8_t const* block) {
    std::array<std::uint32_t, 16> words;
    std::memcpy(words.data(), block, MD5_BLOCK_SIZE);
    auto a = abcd[0];
    auto b = abcd[1];
    auto c = abcd[2];
    auto d = abcd[3];
    for (std::size_t step = 0; step < MD5_SINE_TABLE.size(); ++step) {
        auto const sum = a + round_function(step, b, c, d) + words[word_index(step)] + MD5_SINE_TABLE[step];
        auto const rotated = std::rotl(sum, MD5_ROTATIONS[step]) + b;
        a = d;
        d = c;
        c = b;
        b = rotated;
    }
    abcd[0] += a;
    abcd[1] += b;
    abcd[2] += c;
    abcd[3] += d;
}

void Md5State::finish(Md5Digest* digest) {
    std::array<std::uint8_t, MD5_LENGTH_SIZE> length;
    for (std::size_t index = 0; index < length.size(); ++index) {
        length[index] = static_cast<std::uint8_t>(count[index >> 2] >> ((index & 3) << 3));
    }
    append(MD5_PADDING.data(), static_cast<std::int32_t>(((55 - (count[0] >> 3)) & 63) + 1));
    append(length.data(), static_cast<std::int32_t>(length.size()));
    for (std::size_t index = 0; index < digest->size(); ++index) {
        (*digest)[index] = static_cast<std::uint8_t>(abcd[index >> 2] >> ((index & 3) << 3));
    }
}

}
