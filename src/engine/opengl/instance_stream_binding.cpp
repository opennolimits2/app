#include "engine/opengl/instance_stream_binding.hpp"

namespace engine::opengl {
InstanceStreamBinding& InstanceStreamBinding::instance() {
    static InstanceStreamBinding binding = {};
    return binding;
}
}
