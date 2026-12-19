#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace nolimits {

template <typename Value, std::int32_t capacity>
struct Averager {
    Value inverse_count = 0;
    std::array<Value, capacity> samples = {};
    std::int32_t index = 0;
    std::int32_t count = 0;

    void clear() {
        index = 0;
        count = 0;
        inverse_count = 0;
    }

    void add(Value value) {
        index = index + 1 == capacity ? 0 : index + 1;
        samples[static_cast<std::size_t>(index)] = value;
        if (count >= capacity) {
            return;
        }
        ++count;
        inverse_count = Value(1) / static_cast<Value>(count);
    }

    Value average() const {
        if (count == 0) {
            throw std::runtime_error("averager: no value added yet");
        }
        auto sum = samples[static_cast<std::size_t>(index)];
        if (count < 2) {
            return sum;
        }
        auto position = index;
        for (auto remaining = count - 1; remaining != 0; --remaining) {
            position = position < 1 ? position + capacity - 1 : position - 1;
            sum += samples[static_cast<std::size_t>(position)];
        }
        return sum * inverse_count;
    }
};

}
