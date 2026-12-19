#include "engine/float_classification.hpp"

#include <limits>

namespace engine {

bool is_positive_infinity(double value) {
    return value == std::numeric_limits<double>::infinity();
}

bool is_negative_infinity(double value) {
    return value == -std::numeric_limits<double>::infinity();
}

bool is_positive_infinity_float(float value) {
    return value == std::numeric_limits<float>::infinity();
}

bool is_negative_infinity_float(float value) {
    return value == -std::numeric_limits<float>::infinity();
}

}
