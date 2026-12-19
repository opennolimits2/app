#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/runnable.hpp"

#include <functional>

namespace engine {

struct RunnableFromFunctor : Runnable {
    explicit RunnableFromFunctor(std::function<void()> const& functor);
    void run() override;

    std::function<void()> function;
};

}
