#pragma once

#include "engine/lightwave/object_lws3.hpp"
#include "engine/vector.hpp"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace engine::lightwave {
struct NullObject_LWS3;
struct LayerObject_LWS3;

struct NullObject_LWS3 : Object_LWS3 {
    explicit NullObject_LWS3(std::string const& name);
    NullObject_LWS3* as_null_object() override;
    LayerObject_LWS3* as_layer_object() override;
};
}
