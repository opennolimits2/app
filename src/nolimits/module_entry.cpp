#include "nolimits/module_entry.hpp"

#include "engine/allege.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/track_segment_build.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_slot_modules.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>

namespace nolimits {
namespace {
std::uint32_t checked_count(std::size_t count) {
    ASSERT(count <= UINT32_MAX);
    return static_cast<std::uint32_t>(count);
}
}

void ModuleEntry::append_terminated_text(engine::SharedResourceKey& payload, std::string const& text) {
    auto const* data = text.c_str();
    if (data == nullptr) {
        data = "";
    }
    payload.append(std::strlen(data) + 1, data, false);
}

ModuleEntry::ModuleEntry(engine::FilePath& moved_path, engine::Vector3<float> const& translation) {
    path.assign_moved(moved_path);
    transform.rows = {{{1.0f, 0.0f, 0.0f, translation.x}, {0.0f, 1.0f, 0.0f, translation.y}, {0.0f, 0.0f, 1.0f, translation.z}}};
}

void ModuleEntry::lift_identity(float height) {
    transform = engine::Matrix4x3rm<float>::identity();
    transform.rows[2][3] = height;
}

void ModuleEntry::apply_color(CoasterStyleSettings* settings) const {
    if (replace_color_with_tie) {
        settings->main_color = settings->tie_color;
        return;
    }
    if (replace_color_with_constant) {
        settings->main_color = color.channels;
    }
}

void ModuleEntry::serialize(engine::SharedResourceKey& payload) const {
    auto const flags = static_cast<std::uint32_t>(new_specular) | (static_cast<std::uint32_t>(reserved_option) << 1u) |
                       (static_cast<std::uint32_t>(mirrored) << 2u) | (static_cast<std::uint32_t>(static_object) << 3u);
    payload.append(sizeof(flags), &flags, false);
    auto const replacement_count = checked_count(replacements.size());
    payload.append(sizeof(replacement_count), &replacement_count, false);
    for (auto const& replacement : replacements) {
        append_terminated_text(payload, replacement.old_name);
        append_terminated_text(payload, replacement.new_name);
    }
    auto const camera_count = checked_count(cameras.size());
    payload.append(sizeof(camera_count), &camera_count, false);
    for (auto const& camera : cameras) {
        append_terminated_text(payload, camera.name);
        for (auto const& row : camera.transform.rows) {
            for (auto const component : row) {
                payload.append(sizeof(component), &component, false);
            }
        }
    }
}

namespace {
constexpr float COLOR_CHANNEL_MAXIMUM = 255.0f;
}

void ModuleEntry::read_replacement_color(engine::XMLTagElement const* module_tag) {
    if (module_tag->has_tag_element("replacecolor_main_with_tie")) {
        replace_color_with_tie = true;
        return;
    }
    engine::Vector3<float> constant_color;
    if (!module_tag->get_tag_vector3("replacecolor_main_with_constsrgb", constant_color)) {
        return;
    }
    constant_color.x = constant_color.x / COLOR_CHANNEL_MAXIMUM;
    constant_color.y = constant_color.y / COLOR_CHANNEL_MAXIMUM;
    constant_color.z = constant_color.z / COLOR_CHANNEL_MAXIMUM;
    replace_color_with_constant = true;
    color.set_red_fraction(constant_color.x);
    color.set_green_fraction(constant_color.y);
    color.set_blue_fraction(constant_color.z);
    color.set_alpha(0xff);
}

namespace {
void rotate_when_inverted(TrackStyle const& style, ModuleEntry& entry) {
    if (style.core.inverted) {
        entry.transform.set_rotation_around_z(engine::radians(180.0f));
    }
}
}

void ModuleEntry::place_module(TrackStyle const& style, float x, float y, float z) {
    rotate_when_inverted(style, *this);
    transform.translate_locally(x, y, z);
}
}
