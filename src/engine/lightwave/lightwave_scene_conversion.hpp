#pragma once

#include "engine/lightwave/envelope_lws3.hpp"
#include "engine/node.hpp"
#include "engine/vector.hpp"

#include <vector>

namespace engine::lightwave {

void collect_keyed_values(void* unused, Envelope_LWS3 const* first, Envelope_LWS3 const* second, Envelope_LWS3 const* third,
                          std::vector<Vector3<float>>* values, std::vector<double>* times);

}
