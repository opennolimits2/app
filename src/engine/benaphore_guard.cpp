#include "engine/benaphore_guard.hpp"

#include "engine/benaphore.hpp"

namespace engine {
BenaphoreGuard::BenaphoreGuard(Benaphore& locked) : benaphore(locked) {
    benaphore.lock();
}

BenaphoreGuard::~BenaphoreGuard() {
    benaphore.unlock();
}
}
