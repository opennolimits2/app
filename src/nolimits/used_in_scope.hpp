#pragma once

#include "engine/file_path.hpp"
#include "engine/job_state.hpp"

namespace nolimits {

struct UsedInScope {
    engine::JobState* job = nullptr;

    UsedInScope() = default;
    UsedInScope(UsedInScope const&) = delete;
    UsedInScope& operator=(UsedInScope const&) = delete;

    void begin(engine::JobState& state, engine::FilePath const& path) {
        state.content().used_in.push_back(path);
        job = &state;
    }

    void end() {
        if (job == nullptr) {
            return;
        }
        job->content().used_in.pop_back();
        job = nullptr;
    }

    ~UsedInScope() {
        end();
    }
};

}
