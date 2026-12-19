#include "engine/reflection_cube_map_mipmap_job.hpp"

#include "engine/background_job.hpp"
#include "engine/cube_map.hpp"
#include "engine/render_pass_creation.hpp"

namespace engine {
void ReflectionCubeMapMipmapJob::run() {
    auto* const helper = owner;
    auto remaining = blur_count;
    if (remaining != 0) {
        helper->source_cube_map->convert_to_float_rgb();
        if (remaining >= 1) {
            do {
                helper->source_cube_map->blur();
                --remaining;
            } while (remaining != 0);
        }
        helper->source_cube_map->convert_to_rgba8();
    }
    helper->source_cube_map->compute_mipmaps();
    if (helper->inverted_capability_flag) {
        helper->source_cube_map->fix_seams();
    }
}
}
