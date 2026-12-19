#pragma once

#include "engine/benaphore.hpp"

namespace engine {
struct BenaphoreGuard {
    Benaphore& benaphore;

    explicit BenaphoreGuard(Benaphore& locked);
    ~BenaphoreGuard();
    BenaphoreGuard(BenaphoreGuard const&) = delete;
    BenaphoreGuard& operator=(BenaphoreGuard const&) = delete;
};
}
