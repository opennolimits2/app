#include "engine/job_progress_step.hpp"

#include "engine/gui/gui_progress_dialog.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace engine {

JobProgressStepContent& JobProgressStep::content() {
    return step_content;
}

JobProgressStep::JobProgressStep(JobState* job, std::uint64_t total_count) : step_content{.job = job, .total_count = total_count} {
    auto& steps = job->content().progress_steps;
    if (std::find(steps.begin(), steps.end(), this) != steps.end()) {
        step_content.scale = 0.0;
        return;
    }
    auto scale = 1.0;
    if (!steps.empty() && steps.back() != nullptr) {
        auto& parent = steps.back()->content();
        scale = parent.child_scale;
        parent.child = this;
    }
    steps.push_back(this);
    step_content.scale = scale;
}

JobProgressStep::~JobProgressStep() {
    auto& step = content();
    if (step.job != nullptr) {
        if (step.reserved > 0.0) {
            step.progress = std::min(step.reserved + step.progress, 1.0);
            step.reserved = 0;
        }
        pop(step.job);
        step.job = nullptr;
    }
}

void JobProgressStep::pop(JobState* job) {
    auto& state = job->content();
    auto& steps = state.progress_steps;
    auto const found = std::find(steps.begin(), steps.end(), this);
    if (found == steps.end()) {
        return;
    }
    if (found == steps.end() - 1 && found != steps.begin()) {
        auto& parent = found[-1]->content();
        auto& finished = content();
        auto const share = finished.scale * finished.progress;
        auto const taken = parent.reserved < share ? parent.reserved : share;
        if (taken > 0.0) {
            parent.progress = std::min(taken + parent.progress, 1.0);
            parent.reserved = std::max(parent.reserved - taken, 0.0);
        }
        parent.child = nullptr;
    }
    steps.erase(found);
    state.report_progress();
}

void JobProgressStep::set(std::uint64_t count, char const* text) {
    auto& content = this->content();
    if (content.reserved > 0.0) {
        content.progress = std::min(content.reserved + content.progress, 1.0);
    }
    auto share = 1.0;
    auto const total = content.total_count;
    if (total != 0 && count != 0 && total != count) {
        auto const ratio = static_cast<double>(count) / static_cast<double>(total);
        share = ratio > 0.0 ? std::fmin(ratio, 1.0) : 0.0;
    }
    content.child_scale = share;
    if (content.progress > 0.0) {
        auto const left = 1.0 - content.progress;
        share = left < share ? left : share;
        content.child_scale = share;
    }
    content.reserved = share;
    if (text != nullptr) {
        content.text.assign(text);
    }
    content.job->content().report_progress();
}

void JobProgressStep::update(std::uint64_t count, char const* text) {
    auto& content = this->content();
    content.reserved = 0;
    if (count != 0 && content.total_count != 0) {
        auto const ratio = static_cast<double>(count) / static_cast<double>(content.total_count);
        if (ratio > content.progress) {
            content.progress = ratio > 0.0 ? std::fmin(ratio, 1.0) : 0.0;
        }
    }
    if (text != nullptr) {
        content.text.assign(text);
    }
    content.job->content().report_progress();
}

}
