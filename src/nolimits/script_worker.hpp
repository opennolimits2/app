#pragma once

#include "engine/file_path.hpp"
#include "engine/semaphore.hpp"
#include "engine/thread.hpp"

#include <functional>

namespace nolimits {
struct ScriptWorker {
    engine::Semaphore semaphore;
    engine::Thread thread;

    explicit ScriptWorker(std::function<void()> const& body) : semaphore(1, 0), thread(body) {}
};
}
