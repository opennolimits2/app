#include "engine/dynamic_bit_set.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <utility>

namespace engine {
namespace {

bool remaining_words_clear(std::uint64_t const* words, std::size_t count) {
    for (std::size_t index = 0; index < count; ++index) {
        if (words[index] != 0) {
            return false;
        }
    }
    return true;
}
}

DynamicBitSet::DynamicBitSet() : words(&inline_word), word_capacity(1) {}

DynamicBitSet::DynamicBitSet(std::uint32_t bits) : bit_count(bits) {
    if (bits + 63 < 128) {
        words = &inline_word;
        word_capacity = 1;
        return;
    }
    auto const count = (bits + 63) >> 6;
    heap_words = std::make_unique<std::uint64_t[]>(count);
    words = heap_words.get();
    word_capacity = count;
}

DynamicBitSet::DynamicBitSet(DynamicBitSet&& source) noexcept : bit_count(source.bit_count), word_capacity(source.word_capacity) {
    if (source.uses_inline_word()) {
        inline_word = *source.words;
        words = &inline_word;
        return;
    }
    heap_words = std::move(source.heap_words);
    words = heap_words.get();
    source.words = &source.inline_word;
    source.bit_count = 0;
    source.word_capacity = 1;
}

DynamicBitSet* DynamicBitSet::assign(DynamicBitSet const& source) {
    if (this == &source) {
        return this;
    }
    auto const count = source.word_count();
    if (count > word_capacity) {
        heap_words = std::make_unique_for_overwrite<std::uint64_t[]>(count);
        words = heap_words.get();
        word_capacity = count;
    }
    std::copy_n(source.words, count, words);
    bit_count = source.bit_count;
    return this;
}

bool DynamicBitSet::equals(DynamicBitSet const& other) const {
    auto const own_count = std::size_t{word_count()};
    auto const other_count = std::size_t{other.word_count()};
    auto const common = std::min(other_count, own_count);
    for (std::size_t index = 0; index < common; ++index) {
        if (words[index] != other.words[index]) {
            return false;
        }
    }
    if (other_count == own_count) {
        return true;
    }
    if (!remaining_words_clear(other.words + common, other_count - common)) {
        return false;
    }
    return remaining_words_clear(words + common, own_count - common);
}

void DynamicBitSet::resize(std::uint32_t bits) {
    auto const old_bits = bit_count;
    if (old_bits < bits) {
        auto const new_count = (bits + 63) >> 6;
        auto const old_count = (old_bits + 63) >> 6;
        if (new_count <= old_count) {
            bit_count = bits;
            return;
        }
        if (new_count > word_capacity) {
            auto grown = std::make_unique_for_overwrite<std::uint64_t[]>(new_count);
            std::copy_n(words, old_count, grown.get());
            heap_words = std::move(grown);
            words = heap_words.get();
            word_capacity = new_count;
        }
        auto const cleared_words = static_cast<std::uint32_t>(new_count + ~old_count);
        std::memset(words + old_count, 0, std::size_t{cleared_words} * sizeof(std::uint64_t) + sizeof(std::uint64_t));
        bit_count = bits;
        return;
    }
    if (old_bits == bits) {
        return;
    }
    auto current = old_bits;
    do {
        auto const low_bits = current & 63;
        --current;
        if (low_bits != 1) {
            words[current >> 6] &= ~(std::uint64_t{1} << (current & 63));
        }
    } while (current > bits);
    bit_count = current;
}

bool DynamicBitSet::assign_exclusive_or(DynamicBitSet const& left, DynamicBitSet const& right) {
    resize(std::max(left.bit_count, right.bit_count));
    if (bit_count + 63 < 64) {
        return false;
    }
    auto const count = std::max(std::size_t{word_count()}, std::size_t{1});
    auto const left_count = std::size_t{left.word_count()};
    auto const right_count = std::size_t{right.word_count()};
    auto const* const left_words = left.words;
    auto const* const right_words = right.words;
    auto* const own_words = words;
    auto any = false;
    for (std::size_t index = 0; index != count; ++index) {
        auto const left_word = index < left_count ? left_words[index] : std::uint64_t{0};
        auto const right_word = index < right_count ? right_words[index] : std::uint64_t{0};
        auto const combined = right_word ^ left_word;
        any = any || combined != 0;
        own_words[index] = combined;
    }
    return any;
}
}
