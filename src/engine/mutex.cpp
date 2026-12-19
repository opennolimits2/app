#include "engine/mutex.hpp"

#include "engine/system.hpp"

#include <atomic>
#include <cstdint>
#include <thread>

namespace engine {
namespace {
constexpr std::int32_t DEFAULT_SPIN_COUNT = 4000;

void detect_single_processor() {
    auto& state = single_processor_state();
    if (state != -1) {
        return;
    }
    state = std::thread::hardware_concurrency() == 1;
}
}

Mutex::Mutex() : Mutex(DEFAULT_SPIN_COUNT) {}

Mutex::Mutex(std::int32_t spins) {
    detect_single_processor();
    spin_count = spins;
}

void Mutex::acquire() {
    std::atomic_ref count{lock_count};
    auto expected = 0;
    if (count.compare_exchange_strong(expected, 1, std::memory_order_acquire)) {
        return;
    }
    for (auto remaining = static_cast<std::uint32_t>(spin_count); remaining != 0; --remaining) {
        for (auto yield = 0; yield < 50; ++yield) {
            System::pause_instruction();
        }
        expected = 0;
        if (count.compare_exchange_strong(expected, 1, std::memory_order_acquire)) {
            return;
        }
    }
    if (count.fetch_add(1, std::memory_order_acquire) >= 1) {
        waiting.acquire();
    }
}

void Mutex::release() {
    if (std::atomic_ref{lock_count}.fetch_sub(1, std::memory_order_release) >= 2) {
        waiting.release();
    }
}

void Mutex::lock() {
    auto self = std::this_thread::get_id();
    std::atomic_ref current_owner{owner};
    if (current_owner.load() == self) {
        recursion_count = recursion_count + 1;
        return;
    }
    acquire();
    current_owner.store(self, std::memory_order_release);
    recursion_count = 1;
}

bool Mutex::try_lock() {
    auto self = std::this_thread::get_id();
    std::atomic_ref current_owner{owner};
    if (current_owner.load() == self) {
        recursion_count = recursion_count + 1;
        return true;
    }
    auto expected = 1;
    if (!std::atomic_ref{lock_count}.compare_exchange_strong(expected, 1, std::memory_order_acquire)) {
        return false;
    }
    current_owner.store(self, std::memory_order_release);
    recursion_count = 1;
    return true;
}

void Mutex::unlock() {
    recursion_count = recursion_count - 1;
    if (recursion_count != 0) {
        return;
    }
    std::atomic_ref{owner}.store(std::thread::id{}, std::memory_order_release);
    release();
}

std::int32_t& single_processor_state() {
    static std::int32_t state = -1;
    return state;
}
}
