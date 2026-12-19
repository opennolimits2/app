#include "nolimits/test_bit_shifts.hpp"

#include "engine/log_function.hpp"

#include <cstdint>

namespace nolimits::test {
namespace {
constexpr double LARGEST_INT32 = 2147483647.0;

constexpr double INT64_RANGE = 18446744073709551616.0;
}

void TestBitShifts::run() const {
    for (auto round = 0; round < 200000; ++round) {
        auto const value = static_cast<std::int32_t>(random_signed_fraction() * LARGEST_INT32);
        auto const shift = static_cast<std::int32_t>(random_signed_fraction() * LARGEST_INT32);
        if ((value << shift) != (value << (shift & 0x1f)) || (value >> (shift & 0x7fffffff)) != (value >> (shift & 0x1f))) {
            report_failure("Shift behaviour is different for 32bit");
            return;
        }
        auto const wide_value = static_cast<std::int64_t>(random_signed_fraction() * INT64_RANGE);
        auto const wide_shift = static_cast<std::int64_t>(random_signed_fraction() * INT64_RANGE);
        if ((wide_value << wide_shift) != (wide_value << (wide_shift & 0x3f)) || (wide_value >> wide_shift) != (wide_value >> (wide_shift & 0x3f))) {
            report_failure("Shift behaviour is different for 64bit");
            return;
        }
    }
}
}
