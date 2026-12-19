#include "engine/lightwave/layer_object_lws3.hpp"

#include "engine/lightwave/null_object_lws3.hpp"
#include "engine/lightwave/object_lws3.hpp"

#include <cstdint>
#include <string>

namespace engine::lightwave {
LayerObject_LWS3::LayerObject_LWS3(std::int32_t layer, std::string const& name) : Object_LWS3(name), layer(layer) {}

NullObject_LWS3* LayerObject_LWS3::as_null_object() {
    return nullptr;
}

LayerObject_LWS3* LayerObject_LWS3::as_layer_object() {
    return this;
}
}
