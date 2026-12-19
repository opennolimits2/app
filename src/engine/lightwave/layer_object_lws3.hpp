#pragma once

#include "engine/lightwave/null_object_lws3.hpp"
#include "engine/lightwave/object_lws3.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace engine::lightwave {
struct NullObject_LWS3;
struct LayerObject_LWS3;

struct LayerObject_LWS3 : Object_LWS3 {
    LayerObject_LWS3(std::int32_t layer, std::string const& name);
    NullObject_LWS3* as_null_object() override;
    LayerObject_LWS3* as_layer_object() override;

    std::int32_t layer;
    std::int32_t visibility = 6;
    std::int32_t color = 3;
};
}
