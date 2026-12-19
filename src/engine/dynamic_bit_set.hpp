#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct DynamicBitSet {
    std::uint64_t* words = nullptr;
    std::uint32_t bit_count = 0;
    std::uint32_t word_capacity = 0;
    std::uint64_t inline_word = 0;
    std::unique_ptr<std::uint64_t[]> heap_words;

    DynamicBitSet();
    explicit DynamicBitSet(std::uint32_t bits);
    DynamicBitSet(DynamicBitSet&& source) noexcept;
    DynamicBitSet(DynamicBitSet const&) = delete;
    DynamicBitSet& operator=(DynamicBitSet const&) = delete;
    DynamicBitSet* assign(DynamicBitSet const& source);
    bool equals(DynamicBitSet const& other) const;
    void resize(std::uint32_t bits);
    bool assign_exclusive_or(DynamicBitSet const& left, DynamicBitSet const& right);

    std::uint32_t word_count() const {
        return (bit_count + 63) >> 6;
    }

    bool uses_inline_word() const {
        return words == &inline_word;
    }
};

}
