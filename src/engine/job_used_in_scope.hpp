#pragma once

#include "engine/file_path.hpp"
#include "engine/job_state.hpp"

namespace engine {

struct JobUsedInScope {
    JobState* job;

    JobUsedInScope(JobState& state, FilePath const& path) : job(&state) {
        job->content().used_in.push_back(path);
    }

    JobUsedInScope(JobUsedInScope const&) = delete;
    JobUsedInScope& operator=(JobUsedInScope const&) = delete;

    ~JobUsedInScope() {
        auto& used_in = job->content().used_in;
        if (!used_in.empty()) {
            used_in.pop_back();
        }
    }
};

}
