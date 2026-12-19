#pragma once

#include "engine/lightwave/node_lws3.hpp"
#include "engine/vector.hpp"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace engine::lightwave {
struct NullObject_LWS3;
struct LayerObject_LWS3;

struct Object_LWS3 : Node_LWS3 {
    explicit Object_LWS3(std::string const& name);
    virtual NullObject_LWS3* as_null_object() = 0;
    virtual LayerObject_LWS3* as_layer_object() = 0;

    std::string name;
};
}
