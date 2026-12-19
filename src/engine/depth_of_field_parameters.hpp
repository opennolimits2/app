#pragma once

namespace engine {

struct DepthOfFieldParameters {
    float blur_radius = 0;
    float blur_falloff = 0;
    float near_distance = 0;
    float focus_near = 0;
    float focus_far = 0;

    static DepthOfFieldParameters& instance();
};

}
