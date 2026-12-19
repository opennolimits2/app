#pragma once

#include "engine/parallel_thread_slot.hpp"
#include "engine/pseudo_number_generator.hpp"

#include <string>

namespace engine {

struct LastError {
    LinearCongruentialRandom48 random;
    std::string message;
    ParallelThreadSlot parallel_slot;
    bool taken = false;

    void set(char const* text);
    std::string const& take();
};

}
