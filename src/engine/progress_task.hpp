#pragma once

#include <functional>

namespace engine {

struct ProgressTask {
    std::function<void()> work;
    std::function<void(bool)> report_progress;

    void set_work(std::function<void()> const& function);
    void set_report_progress(std::function<void(bool)> const& function);
    void run();
};

}
