#pragma once

#include "engine/vector.hpp"
#include "nolimits/model_color_detail.hpp"
#include "nolimits/support_footer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct SupportFooterDescription {
    std::int32_t level_of_detail;
    FooterType type;
    float width;
    float height;
    FooterConnectionStyle connection_style;
    bool has_mount;
    bool has_bolt_ring;
    bool has_detailed_beam;
    ModelColorDetail model_color_detail;
    float mount_offset;
    float beam_size;
    bool beam_rectangular;
    engine::Vector3<float> beam_direction;
    bool applies_instancing_flags;
    bool has_secondary_mesh;
    bool cached;
    SupportFooterColor color;

    void initialize_defaults();
};
}
