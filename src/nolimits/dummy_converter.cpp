#include "nolimits/dummy_converter.hpp"

namespace nolimits {
double DummyConverter::convert(double value) const {
    return value;
}

double DummyConverter::convert_back(double value) const {
    return value;
}
}
