#include "engine/lightwave/null_object_lws3.hpp"

#include "engine/lightwave/layer_object_lws3.hpp"
#include "engine/lightwave/object_lws3.hpp"

#include <string>

namespace engine::lightwave {
NullObject_LWS3::NullObject_LWS3(std::string const& name) : Object_LWS3(name) {}

NullObject_LWS3* NullObject_LWS3::as_null_object() {
    return this;
}

LayerObject_LWS3* NullObject_LWS3::as_layer_object() {
    return nullptr;
}
}
