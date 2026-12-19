#include "nolimits/test.hpp"

#include "engine/log_function.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/test_bit_shifts.hpp"
#include "nolimits/test_nan_detection.hpp"

namespace nolimits {

void run_self_tests() {
    test::Test* registered = nullptr;
    test::TestBitShifts bit_shifts(registered, true);
    registered = &bit_shifts;
    test::TestNaNDetection nan_detection(registered, true);
    registered = &nan_detection;
    auto announced = false;
    for (auto* current = registered; current != nullptr; current = current->next) {
        if (!current->quiet) {
            engine::leveled_log()(engine::LogLevel::notice, "%s", ".................\n");
            current->log_name();
            announced = true;
        }
        current->run();
    }
    if (announced) {
        engine::leveled_log()(engine::LogLevel::notice, "%s", ".................\n");
    }
}
}
