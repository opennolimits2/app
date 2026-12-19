#include "engine/lightwave/still_clip_lwo2.hpp"

#include "engine/lightwave/lightwave_object.hpp"

#include <cstdint>
#include <string>

namespace engine::lightwave {
StillClip_LWO2::StillClip_LWO2(std::int32_t clip_index, std::string const& clip_file_name) : file_name(clip_file_name) {
    index = clip_index;
    is_still = true;
}
}
