#include "engine/lowlevelshader/constant_vector.hpp"

namespace engine::lowlevelshader::parser {
ConstantVector::ConstantVector(float value) : values{value, value, value, value}, scalar(true) {}

ConstantVector::ConstantVector(float first, float second, float third, float fourth) : values{first, second, third, fourth}, scalar(false) {}
}
