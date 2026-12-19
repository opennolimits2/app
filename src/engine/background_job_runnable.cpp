#include "engine/background_job_runnable.hpp"

#include "engine/thread.hpp"

#include <cstdint>

namespace engine {
BackgroundJobRunnable::BackgroundJobRunnable(std::int32_t index) : queue_index(index) {
}
}
