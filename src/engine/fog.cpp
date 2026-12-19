#include "engine/fog.hpp"

#include "engine/renderer_static_flags.hpp"

namespace engine {

float scaled_fog_density(float density) {
    return density / 0.83255464f;
}

void set_fog(Vector4<float> const* color, float density) {
    fog_active() = true;
    active_fog_color() = {.x = color->x, .y = color->y, .z = color->z};
    auto& parameters = distance_fog_parameters();
    parameters.x = color->x;
    parameters.y = color->y;
    parameters.z = color->z;
    parameters.w = scaled_fog_density(density);
    active_fog_density() = density;
}

void disable_fog() {
    fog_active() = false;
    active_fog_color() = {};
    distance_fog_parameters() = {};
    active_fog_density() = 0;
}

bool& fog_active() {
    return RendererStaticFlags::instance().fog_active;
}

Vector3<float>& active_fog_color() {
    static Vector3<float> color = {};
    return color;
}

float& active_fog_density() {
    static float density = 1.0f;
    return density;
}

Vector4<float>& distance_fog_parameters() {
    static Vector4<float> parameters = {};
    return parameters;
}

}
