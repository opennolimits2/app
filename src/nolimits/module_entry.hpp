#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/vector.hpp"
#include "nolimits/slot_decal.hpp"
#include "nolimits/track_slot_build.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct XMLTagElement;
}

namespace nolimits {
struct CoasterStyleSettings;
struct TrackStyle;

struct ModuleEntry {
    std::vector<ModuleReplacement> replacements;
    std::vector<ModuleCamera> cameras;
    std::vector<SlotDecal> decals;
    engine::Matrix4x3rm<float> transform = engine::Matrix4x3rm<float>::identity();
    engine::FilePath path;
    float wheel_scale = 1.0f;
    bool static_object = false;
    bool new_specular = false;
    bool reserved_option = false;
    bool mirrored = false;
    bool wheel_flip = false;
    bool replace_color_with_tie = false;
    bool replace_color_with_constant = false;
    engine::PackedColor color = {.channels = 0xff000000u};

    ModuleEntry() = default;
    ModuleEntry(engine::FilePath& moved_path, engine::Vector3<float> const& translation);
    void serialize(engine::SharedResourceKey& payload) const;
    void apply_color(CoasterStyleSettings* settings) const;
    void lift_identity(float height);
    void read_replacement_color(engine::XMLTagElement const* module_tag);
    void read_cameras(engine::XMLTagElement const* module_tag);
    void place_module(TrackStyle const& style, float x, float y, float z);

private:
    static void append_terminated_text(engine::SharedResourceKey& payload, std::string const& text);
};
}
