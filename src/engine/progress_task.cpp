#include "engine/progress_task.hpp"

#include "engine/background_job.hpp"
#include "engine/gui/gui_modal.hpp"

#include <atomic>
#include <functional>

namespace engine {

void ProgressTask::set_work(std::function<void()> const& function) {
    work = function;
}

void ProgressTask::set_report_progress(std::function<void(bool)> const& function) {
    report_progress = function;
}

void ProgressTask::run() {
    if (!work) {
        return;
    }
    auto const job = make_function_background_job(work);
    if (job.get() == nullptr) {
        return;
    }
    job->enqueue(BackgroundJobPriority::normal);
    auto interrupted = false;
    while (!std::atomic_ref{job->finished}.load(std::memory_order_acquire)) {
        interrupted = process_messages(true) || interrupted;
        if (report_progress) {
            report_progress(interrupted);
        }
    }
    job->wait_until_finished();
}

}
