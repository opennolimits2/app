#include "nolimits/test_nan_detection.hpp"

#include "engine/log_function.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/scalar_math.hpp"
#include "engine/string_tools.hpp"

#include <cmath>

namespace nolimits::test {
void TestNaNDetection::run() const {
    auto const not_a_number_float = engine::signaling_not_a_number_float();
    if (!std::isnan(not_a_number_float)) {
        report_failure("NaNf detection failure");
    }
    auto const not_a_number_double = engine::signaling_not_a_number();
    if (!std::isnan(not_a_number_double)) {
        report_failure("NaNd detection failure");
    }
    auto const random_float = static_cast<float>(engine::random_fraction());
    auto const random_double = engine::random_fraction();
    auto const float_above = random_float + 1.0f;
    auto const float_below = random_float + -1.0f;
    if (std::isnan(random_float)) {
        report_failure("NaNf detection failure (fcmpl) a");
    }
    if (!(float_above > random_float)) {
        report_failure("NaNf detection failure (fcmpl) b");
    }
    if (float_below >= random_float) {
        report_failure("NaNf detection failure (fcmpl) c");
    }
    if (not_a_number_float >= random_float) {
        report_failure("NaNf detection failure (fcmpl) d");
    }
    if (not_a_number_float <= random_float) {
        report_failure("NaNf detection failure (fcmpl) e");
    }
    if (!std::isnan(not_a_number_float)) {
        report_failure("NaNf detection failure (fcmpl) f");
    }
    if (std::isnan(random_float)) {
        report_failure("NaNf detection failure (fcmpg) g");
    }
    if (float_above <= random_float) {
        report_failure("NaNf detection failure (fcmpg) h");
    }
    if (!(float_below < random_float)) {
        report_failure("NaNf detection failure (fcmpg) i");
    }
    if (not_a_number_float <= random_float) {
        report_failure("NaNf detection failure (fcmpg) j");
    }
    if (not_a_number_float >= random_float) {
        report_failure("NaNf detection failure (fcmpg) k");
    }
    if (!std::isnan(not_a_number_float)) {
        report_failure("NaNf detection failure (fcmpg) l");
    }
    auto const double_above = random_double + 1.0;
    auto const double_below = random_double + -1.0;
    if (std::isnan(random_double)) {
        report_failure("NaNd detection failure (dcmpl) m");
    }
    if (!(double_above > random_double)) {
        report_failure("NaNd detection failure (dcmpl) n");
    }
    if (double_below >= random_double) {
        report_failure("NaNd detection failure (dcmpl) o");
    }
    if (not_a_number_double >= random_double) {
        report_failure("NaNd detection failure (dcmpl) p");
    }
    if (not_a_number_double <= random_double) {
        report_failure("NaNd detection failure (dcmpl) q");
    }
    if (!std::isnan(not_a_number_double)) {
        report_failure("NaNd detection failure (dcmpl) r");
    }
    if (std::isnan(random_double)) {
        report_failure("NaNd detection failure (dcmpg) s");
    }
    if (double_above <= random_double) {
        report_failure("NaNd detection failure (dcmpg) t");
    }
    if (!(double_below < random_double)) {
        report_failure("NaNd detection failure (dcmpg) u");
    }
    if (not_a_number_double <= random_double) {
        report_failure("NaNd detection failure (dcmpg) v");
    }
    if (not_a_number_double >= random_double) {
        report_failure("NaNd detection failure (dcmpg) w");
    }
    if (!std::isnan(not_a_number_double)) {
        report_failure("NaNd detection failure (dcmpg) x");
    }
}
}
