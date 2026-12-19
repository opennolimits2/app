#include "nolimits/day_sim_light.hpp"

#include "nolimits/dynamic_day_sim.hpp"
#include "nolimits/rendered_park.hpp"

namespace nolimits {
float DaySimLight::sky_light_source_intensity() const {
    if (enabled == 0) {
        return 0;
    }
    auto const ambient_sum = (ambient.x + ambient.y) + ambient.z;
    auto const diffuse_sum = (diffuse.x + diffuse.y) + diffuse.z;
    auto const weighted = diffuse_sum * 0.5f + ambient_sum;
    auto const specular_sum = (source.specular.x + source.specular.y) + source.specular.z;
    return specular_sum * 0.1f + weighted;
}
}
