#include "nolimits/track_style.hpp"

#include "engine/renderer.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_segment_build.hpp"

#include <memory>
#include <string_view>

namespace nolimits {
std::shared_ptr<engine::Texture> const& default_pattern_texture() {
    static std::shared_ptr<engine::Texture> const texture;
    return texture;
}

}
