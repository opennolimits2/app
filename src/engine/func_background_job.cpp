#include "engine/func_background_job.hpp"

#include "engine/thread.hpp"

#include <functional>

namespace engine {
FuncBackgroundJob::FuncBackgroundJob(std::function<void()> const& job_function) : function(job_function) {}

void FuncBackgroundJob::run() {
    function();
}
}
