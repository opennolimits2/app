#include "nolimits/scene_object_data.hpp"

#include "engine/allege.hpp"
#include "engine/face_list.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/mesh_strip.hpp"
#include "engine/moving_object.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_face_list.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/string_tools.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/main.hpp"
#include "nolimits/model_object_names.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_clip.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_light_source.hpp"
#include "nolimits/scene_object_user_color.hpp"
#include "nolimits/settings.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr engine::Vector3<float> DEFAULT_BASE_OFFSET = {.x = 0.0f, .y = 0.0f, .z = 0.0f};

constexpr engine::Vector3<float> DEFAULT_BASE_SCALE = {.x = 1.0f, .y = 1.0f, .z = 1.0f};

constexpr std::uint32_t flags_kept_mask = 0xf0000000;

constexpr std::uint32_t flags_default = 0x400030;
}

SceneObjectData::SceneObjectData() {
    reset();
}

void SceneObjectData::reset() {
    auto const previous_flags = flags;
    base_offset = DEFAULT_BASE_OFFSET;
    base_scale = DEFAULT_BASE_SCALE;
    base_rotation = {};
    random_scale_variation = {};
    random_rotation_variation = {};
    reserved_distances = {1000.0f, 2000.0f};
    autoplant_spacing_distance = 1.0f;
    autoplant_spacing_jitter = 0.0f;
    autoplant_max_distance_variation = 0.0f;
    flags = (previous_flags & flags_kept_mask) | flags_default;
    files.clear();
    model_path.clear();
    content_path.clear();
    lods.clear();
    clips.clear();
    light_sources.clear();
    scripts.clear();
    description.clear();
    default_instance_name.clear();
    preview_path.clear();
    user_colors.clear();
    user_texture_slots.clear();
}

SceneObjectData::~SceneObjectData() = default;

namespace {
using engine::FilePath;

using engine::XMLTagElement;

constexpr float DEFAULT_FADE_DISTANCE_FACTOR = 0.3f;

constexpr float MINIMUM_FADE_DISTANCE_FACTOR = 0.01f;

constexpr float MINIMUM_AUTOPLANT_SPACING_DISTANCE = 0.1f;

constexpr std::size_t MAXIMUM_USER_TEXTURE_SLOTS = 16;

constexpr std::uint32_t USER_COLOR_COUNT = 16;

constexpr char MESSAGE_EMPTY_MODEL_PATH[] = "No path attribute found in <model> tag";

constexpr char MESSAGE_MISSING_MODEL[] = "No <model> tag found.";

constexpr char MESSAGE_MISSING_SCENE_OBJECT[] = "No <sceneobject> tag found.";

struct SceneObjectLoader {
    SceneObjectData& data;
    engine::JobState& job;
    bool allow_skinning;
    std::string text;
    std::string material_name;
    FilePath directory;
    FilePath resolved_path;
    FilePath file_path;
    bool valid = true;

    static void read_non_negative_float(XMLTagElement const& tag, char const* name, float& value) {
        tag.get_float_attribute(name, value);
        if (value < 0.0f) {
            value = 0.0f;
        }
    }

    static void read_flag(XMLTagElement const& tag, char const* name, std::uint32_t& flags, std::uint32_t mask) {
        auto value = (flags & mask) != 0;
        tag.get_bool_attribute(name, value);
        flags = (flags & ~mask) | (value ? mask : 0u);
    }

    static void normalize_direction(engine::Vector3<float>& direction, float z, engine::Vector3<float> const& fallback) {
        auto x = direction.x;
        auto y = direction.y;
        auto length_squared = y * y;
        length_squared = x * x + length_squared;
        length_squared = z * z + length_squared;
        if (length_squared < FLT_MIN) {
            z = fallback.z;
            y = fallback.y;
            x = fallback.x;
        }
        auto length = y * y;
        length = x * x + length;
        length = z * z + length;
        length = std::sqrt(length);
        if (length < 0x1p-22f) {
            direction.y = 0.0f;
            direction.x = 0.0f;
            direction.z = 0.0f;
            return;
        }
        auto const reciprocal = 1.0f / length;
        direction.x = x * reciprocal;
        direction.y = y * reciprocal;
        direction.z = z * reciprocal;
    }

    static void clamp_fade_distance_factor(float& factor) {
        auto const value = factor;
        auto const clamped = value > MINIMUM_FADE_DISTANCE_FACTOR ? std::fmin(value, 0.99f) : MINIMUM_FADE_DISTANCE_FACTOR;
        factor = std::isnan(value) ? DEFAULT_FADE_DISTANCE_FACTOR : clamped;
    }

    void warn_with_path(char const* format) {
        std::string path_text;
        file_path.get_text(path_text);
        engine::log_warning(format, path_text.c_str());
    }

    void fail(char const* message) {
        job.add_path_error_formatted(file_path, message);
        job.add_file_failure(file_path, false);
        valid = false;
    }

    void resolve_text_into(FilePath& result) {
        FilePath const relative(text);
        directory.resolve_relative(relative, result);
    }

    void register_file() {
        resolve_text_into(resolved_path);
        valid = true;
        data.files.try_emplace(material_name, resolved_path);
    }

    void parse_lod(XMLTagElement const& tag) {
        if (!tag.get_attribute("path", text)) {
            warn_with_path("%s: No 'path' attribute in <lod> tag, ignoring LOD.");
            return;
        }
        double distance_value;
        if (!tag.get_double_attribute("distance", distance_value)) {
            warn_with_path("%s: None or invalid 'distance' attribute in <lod> tag, ignoring LOD.");
            return;
        }
        auto const distance = static_cast<float>(distance_value);
        if (!(distance > 0.0f)) {
            engine::log_warning("Invalid 'distance' value in <lod> tag, ignoring LOD.\n");
            return;
        }
        SceneObjectLod entry;
        entry.distance = 0.0f;
        entry.fade_distance_factor = DEFAULT_FADE_DISTANCE_FACTOR;
        double fade_value;
        if (tag.get_double_attribute("fadedistancefactor", fade_value)) {
            entry.fade_distance_factor = static_cast<float>(fade_value);
            clamp_fade_distance_factor(entry.fade_distance_factor);
        }
        resolve_text_into(entry.path);
        if (entry.path.text.empty()) {
            return;
        }
        entry.distance = distance;
        data.lods.push_back(entry);
    }

    void parse_clip(XMLTagElement const& tag) {
        SceneObjectClip entry;
        entry.distance = 0.0f;
        entry.fade_distance_factor = DEFAULT_FADE_DISTANCE_FACTOR;
        entry.whole_model = !tag.get_attribute("mesh", entry.mesh);
        double fade_value;
        if (tag.get_double_attribute("fadedistancefactor", fade_value)) {
            entry.fade_distance_factor = static_cast<float>(fade_value);
            clamp_fade_distance_factor(entry.fade_distance_factor);
        }
        double distance_value;
        if (!tag.get_double_attribute("distance", distance_value)) {
            engine::log_warning("No distance attribute in <clip> tag, ignoring clip\n");
            return;
        }
        entry.distance = static_cast<float>(distance_value);
        if (!(entry.distance > 0.0f)) {
            engine::log_warning("Invalid distance value in <clip> tag, ignoring clip\n");
            return;
        }
        data.clips.push_back(entry);
    }

    bool parse_model(XMLTagElement const& model) {
        if (!model.get_attribute("path", text)) {
            fail(MESSAGE_EMPTY_MODEL_PATH);
            return false;
        }
        resolve_text_into(data.model_path);
        auto children = model.tag_elements();
        while (auto* const child = children.next()) {
            if (child->name == "lod") {
                parse_lod(*child);
            } else if (child->name == "clip") {
                parse_clip(*child);
            } else if (child->name == "content") {
                if (child->get_text(text)) {
                    resolve_text_into(data.content_path);
                }
            }
        }
        return true;
    }

    void parse_param(XMLTagElement const& tag) {
        auto& flags = data.flags;
        read_flag(tag, "worldentity", flags, scene_object_flags::world_entity);
        read_flag(tag, "playkeyframeloop", flags, scene_object_flags::PLAY_KEYFRAME_LOOP);
        read_flag(tag, "randomkeyframestart", flags, scene_object_flags::RANDOM_KEYFRAME_START);
        read_flag(tag, "lodfading", flags, scene_object_flags::LOD_FADING);
        read_flag(tag, "lodfadingoutdirect", flags, scene_object_flags::LOD_FADING_OUT_DIRECT);
        if (allow_skinning) {
            read_flag(tag, "skinning", flags, scene_object_flags::skinning);
        }
        read_flag(tag, "lockonterrain", flags, scene_object_flags::LOCK_ON_TERRAIN);
        read_flag(tag, "hiderot", flags, scene_object_flags::HIDE_ROTATION);
        read_flag(tag, "allowrot", flags, scene_object_flags::ALLOW_ROTATION);
        read_flag(tag, "allowscale", flags, scene_object_flags::ALLOW_SCALE);
        read_flag(tag, "customuniformscale", flags, scene_object_flags::CUSTOM_UNIFORM_SCALE);
        read_flag(tag, "forceuniformscale", flags, scene_object_flags::FORCE_UNIFORM_SCALE);
        read_flag(tag, "usemeshoriginaspivot", flags, scene_object_flags::use_mesh_origin_as_pivot);
        read_flag(tag, "force3dssmoothing", flags, scene_object_flags::FORCE_3DS_SMOOTHING);
        tag.get_float_attribute("baseoffsetx", data.base_offset.x);
        tag.get_float_attribute("baseoffsety", data.base_offset.y);
        tag.get_float_attribute("baseoffsetz", data.base_offset.z);
        tag.get_float_attribute("basescalex", data.base_scale.x);
        tag.get_float_attribute("basescaley", data.base_scale.y);
        tag.get_float_attribute("basescalez", data.base_scale.z);
        tag.get_float_attribute("baserotx", data.base_rotation.x);
        tag.get_float_attribute("baseroty", data.base_rotation.y);
        tag.get_float_attribute("baserotz", data.base_rotation.z);
        read_flag(tag, "randomrotx", flags, scene_object_flags::RANDOM_ROTATION_X);
        read_flag(tag, "randomroty", flags, scene_object_flags::RANDOM_ROTATION_Y);
        read_flag(tag, "randomrotz", flags, scene_object_flags::RANDOM_ROTATION_Z);
        read_non_negative_float(tag, "randomrotvariationx", data.random_rotation_variation.x);
        read_non_negative_float(tag, "randomrotvariationy", data.random_rotation_variation.y);
        read_non_negative_float(tag, "randomrotvariationz", data.random_rotation_variation.z);
        read_flag(tag, "randomscalex", flags, scene_object_flags::RANDOM_SCALE_X);
        read_flag(tag, "randomscaley", flags, scene_object_flags::RANDOM_SCALE_Y);
        read_flag(tag, "randomscalez", flags, scene_object_flags::RANDOM_SCALE_Z);
        read_flag(tag, "uniformrandomscale", flags, scene_object_flags::UNIFORM_RANDOM_SCALE);
        read_non_negative_float(tag, "randomscalevariationx", data.random_scale_variation.x);
        read_non_negative_float(tag, "randomscalevariationy", data.random_scale_variation.y);
        read_non_negative_float(tag, "randomscalevariationz", data.random_scale_variation.z);
        read_flag(tag, "adjustterrainslope", flags, scene_object_flags::ADJUST_TERRAIN_SLOPE);
        read_flag(tag, "autoplant", flags, scene_object_flags::AUTOPLANT);
        tag.get_float_attribute("autoplantspacingdist", data.autoplant_spacing_distance);
        auto spacing_distance = data.autoplant_spacing_distance;
        if (spacing_distance <= 0.0f) {
            flags &= ~scene_object_flags::AUTOPLANT;
            spacing_distance = 1.0f;
        } else {
            spacing_distance = spacing_distance > MINIMUM_AUTOPLANT_SPACING_DISTANCE
                                   ? std::fmin(spacing_distance, 1000.0f)
                                   : MINIMUM_AUTOPLANT_SPACING_DISTANCE;
        }
        data.autoplant_spacing_distance = spacing_distance;
        double jitter_value;
        if (tag.get_double_attribute("autoplantspacingjitter", jitter_value)) {
            auto const jitter = static_cast<float>(jitter_value);
            data.autoplant_spacing_jitter = jitter > 0.0f ? std::fmin(jitter, 1.0f) : 0.0f;
        }
        double variation_value;
        if (tag.get_double_attribute("autoplantmaxdistvariation", variation_value)) {
            auto const variation = static_cast<float>(variation_value);
            data.autoplant_max_distance_variation = variation > 0.0f ? std::fmin(variation, 1.0f) : 0.0f;
        }
    }

    void parse_sprite(XMLTagElement const& tag) {
        data.top_view = std::make_unique<SceneObjectTopView>(
            SceneObjectTopView{.angle_limit = 45.0f, .view_count = 8, .enabled = true});
        tag.get_bool_attribute("withtopview", data.top_view->enabled);
        auto* const top_view = data.top_view.get();
        double angle_limit;
        if (tag.get_double_attribute("topviewanglelimit", angle_limit)) {
            top_view->angle_limit = static_cast<float>(angle_limit);
        }
    }

    void parse_use_shader(XMLTagElement const& tag) {
        if (tag.get_attribute("material", material_name) && tag.get_attribute("shader", text) && !engine::is_blank(material_name.c_str()) &&
            !engine::is_blank(text.c_str())) {
            register_file();
            return;
        }
        warn_with_path("%s: Ignoring incomplete <useshader> tag");
        valid = false;
    }

    void parse_material_path(XMLTagElement const& tag) {
        if (tag.get_attribute("name", material_name)) {
            static_cast<void>(engine::is_blank(material_name.c_str()));
        }
        if (tag.get_text(text) && !engine::is_blank(text.c_str())) {
            register_file();
            return;
        }
        warn_with_path("%s: Ignoring incomplete <materialpath> tag");
        valid = false;
    }

    void parse_user_color(XMLTagElement const& tag) {
        std::int32_t index = -1;
        auto const found = tag.get_tag_int32("index", index);
        if (found) {
            if (static_cast<std::uint32_t>(index) >= USER_COLOR_COUNT) {
                return;
            }
            if (data.user_color(index) != nullptr) {
                return;
            }
        } else {
            for (std::uint32_t slot = 0; slot < USER_COLOR_COUNT; ++slot) {
                if (data.user_color(static_cast<std::int32_t>(slot)) == nullptr) {
                    index = static_cast<std::int32_t>(slot);
                    break;
                }
            }
            if (static_cast<std::uint32_t>(index) >= USER_COLOR_COUNT) {
                return;
            }
        }
        auto* const added = data.add_user_color(index);
        if (added == nullptr) {
            return;
        }
        auto& slot = *added;
        tag.get_tag_text("label", slot.label);
        tag.get_tag_text("lightsources", slot.light_sources);
        auto* const default_color = tag.find_tag_element("defaultcolor");
        if (default_color == nullptr) {
            return;
        }
        double red_value;
        auto const red_found = default_color->get_double_attribute("r", red_value);
        auto const red = red_found ? static_cast<float>(red_value) : 0.0f;
        double green_value;
        auto const green_found = default_color->get_double_attribute("g", green_value);
        auto const green = green_found ? static_cast<float>(green_value) : 0.0f;
        double blue_value;
        auto const blue_found = default_color->get_double_attribute("b", blue_value);
        auto const blue = blue_found ? static_cast<float>(blue_value) : 0.0f;
        slot.default_color.set_red_fraction(red);
        slot.default_color.set_green_fraction(green);
        slot.default_color.set_blue_fraction(blue);
        slot.default_color.set_alpha(0xff);
    }

    void parse_user_texture(XMLTagElement const& tag) {
        if (data.user_texture_slots.size() > MAXIMUM_USER_TEXTURE_SLOTS - 1) {
            return;
        }
        SceneObjectUserTextureSlot slot;
        tag.get_tag_text("label", slot.label);
        tag.get_tag_text("defaultpath", text);
        resolve_text_into(slot.path);
        if (slot.label.empty() || slot.path.text.empty()) {
            return;
        }
        tag.get_tag_text("description", slot.description);
        data.user_texture_slots.push_back(slot);
    }

    void parse_halo(XMLTagElement const& tag, SceneObjectLightSource& entry) {
        tag.get_float_attribute("zoffset", entry.halo_z_offset);
        read_non_negative_float(tag, "size", entry.halo_size);
        double intensity_value;
        auto const intensity_found = tag.get_double_attribute("intensity", intensity_value);
        auto const intensity = intensity_found ? static_cast<float>(intensity_value) : entry.halo_intensity;
        entry.halo_intensity = intensity > 0.0f ? std::fmin(intensity, 1.0f) : 0.0f;
        entry.halo_visible = entry.halo_size > 0.0f && entry.halo_intensity > 0.0f;
    }

    void parse_volume(XMLTagElement const& tag, SceneObjectLightSource& entry) {
        entry.has_volume = true;
        read_non_negative_float(tag, "range", entry.volume_range);
        read_non_negative_float(tag, "intensity", entry.volume_intensity);
        read_non_negative_float(tag, "size", entry.volume_size);
    }

    void parse_light_source_children(XMLTagElement const& tag, SceneObjectLightSource& entry) {
        auto children = tag.tag_elements();
        while (auto* const child = children.next()) {
            if (child->name == "name") {
                child->get_text(entry.name);
            } else if (child->name == "parent") {
                child->get_text(entry.parent);
            } else if (child->name == "position") {
                child->get_float_attribute("x", entry.position.x);
                child->get_float_attribute("y", entry.position.y);
                child->get_float_attribute("z", entry.position.z);
            } else if (child->name == "direction") {
                child->get_float_attribute("x", entry.direction.x);
                child->get_float_attribute("y", entry.direction.y);
                auto z = entry.direction.z;
                child->get_float_attribute("z", z);
                normalize_direction(entry.direction, z, {.x = 0.0f, .y = 0.0f, .z = -1.0f});
            } else if (child->name == "upvector") {
                child->get_float_attribute("x", entry.up_vector.x);
                child->get_float_attribute("y", entry.up_vector.y);
                auto z = entry.up_vector.z;
                child->get_float_attribute("z", z);
                normalize_direction(entry.up_vector, z, {.x = 0.0f, .y = 1.0f, .z = 0.0f});
            } else if (child->name == "halo") {
                parse_halo(*child, entry);
            } else if (child->name == "volume") {
                parse_volume(*child, entry);
            } else if (child->name == "shadow") {
                entry.has_shadow = true;
            } else if (child->has_name("customcookietexturepath")) {
                if (child->get_text(text)) {
                    resolve_text_into(entry.cookie_texture_path);
                }
            }
        }
    }

    void parse_light_source(XMLTagElement const& tag) {
        if (!tag.get_attribute("type", text)) {
            warn_with_path("%s: Ignoring lightsource tag because of missing type attribute");
            return;
        }
        auto const is_spot_type = text == "spot";
        auto const is_point_type = text == "point";
        if (!is_spot_type && !is_point_type) {
            warn_with_path("%s: Ignoring lightsource tag because of unsupported type");
            return;
        }
        SceneObjectLightSource entry;
        entry.position = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
        entry.direction = {.x = 0.0f, .y = 0.0f, .z = -1.0f};
        entry.up_vector = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
        entry.color = {.channels = 0xffffffff};
        entry.range = 1.0f;
        entry.intensity = 1.0f;
        entry.spot_cutoff = 30.0f;
        entry.spot_exponent = 25.0f;
        entry.halo_z_offset = 0.0f;
        entry.halo_size = 1.0f;
        entry.halo_intensity = 1.0f;
        entry.sample_radius = 0.0f;
        entry.volume_range = 1.0f;
        entry.volume_size = 0.0f;
        entry.volume_intensity = 1.0f;
        entry.node_index = -1;
        entry.is_spot = false;
        entry.halo_visible = false;
        entry.has_volume = false;
        entry.effects_only = false;
        entry.has_shadow = false;
        entry.from_model = false;
        tag.get_bool_attribute("frommodel", entry.from_model);
        if (!is_point_type) {
            entry.is_spot = true;
        }
        tag.get_bool_attribute("effectsonly", entry.effects_only);
        tag.get_float_attribute("range", entry.range);
        tag.get_float_attribute("intensity", entry.intensity);
        double spot_cutoff_value;
        auto const spot_cutoff_found = tag.get_double_attribute("spotcutoff", spot_cutoff_value);
        auto const spot_cutoff = spot_cutoff_found ? static_cast<float>(spot_cutoff_value) : entry.spot_cutoff;
        entry.spot_cutoff = spot_cutoff > 0.0f ? std::fmin(spot_cutoff, 89.0f) : 0.0f;
        double spot_exponent_value;
        auto const spot_exponent_found = tag.get_double_attribute("spotexponent", spot_exponent_value);
        auto const spot_exponent = spot_exponent_found ? static_cast<float>(spot_exponent_value) : entry.spot_exponent;
        entry.spot_exponent = spot_exponent > 0.0f ? std::fmin(spot_exponent, 128.0f) : 0.0f;
        std::uint32_t color;
        if (tag.get_tag_color("color", color)) {
            entry.color.channels = color;
        }
        parse_light_source_children(tag, entry);
        data.light_sources.push_back(entry);
    }

    void parse_description_children(XMLTagElement const& scene_object_tag) {
        data.scripts.load(job, scene_object_tag, file_path);
        auto children = scene_object_tag.tag_elements();
        while (auto* const child = children.next()) {
            if (child->name == "param") {
                parse_param(*child);
            } else if (child->name == "sprite") {
                parse_sprite(*child);
            } else if (child->name == "useshader") {
                parse_use_shader(*child);
            } else if (child->name == "usercolor") {
                parse_user_color(*child);
            } else if (child->name == "materialpath") {
                parse_material_path(*child);
            } else if (child->name == "usertexture") {
                parse_user_texture(*child);
            } else if (child->name == "lightsource") {
                parse_light_source(*child);
            }
        }
    }

    void settle_flags(bool is_public) {
        auto& flags = data.flags;
        auto updated = is_public ? flags : (flags | scene_object_flags::PRIVATE_OBJECT);
        auto const is_world_entity = (updated & scene_object_flags::world_entity) != 0;
        if (is_world_entity) {
            updated &= ~(scene_object_flags::PLAY_KEYFRAME_LOOP | scene_object_flags::skinning | scene_object_flags::LOD_FADING |
                         scene_object_flags::LOD_FADING_OUT_DIRECT);
        }
        auto const plays_keyframe_loop = (updated & scene_object_flags::PLAY_KEYFRAME_LOOP) != 0;
        auto adjusted = plays_keyframe_loop ? updated : (updated & ~scene_object_flags::RANDOM_KEYFRAME_START);
        auto const scale_flags = adjusted & (scene_object_flags::ALLOW_SCALE | scene_object_flags::CUSTOM_UNIFORM_SCALE);
        auto const is_animated_public_object = !is_world_entity && plays_keyframe_loop && is_public;
        if (scale_flags != scene_object_flags::CUSTOM_UNIFORM_SCALE && is_animated_public_object) {
            return;
        }
        if (scale_flags == scene_object_flags::CUSTOM_UNIFORM_SCALE) {
            adjusted &= ~scene_object_flags::CUSTOM_UNIFORM_SCALE;
        }
        flags = adjusted;
    }

    bool parse_scene_object(XMLTagElement const& tag, bool is_public) {
        tag.get_tag_text("description", data.description);
        tag.get_tag_text("defaultinstancename", data.default_instance_name);
        tag.get_tag_text("uniqueidentifier", data.unique_identifier);
        if (auto* const preview = tag.find_tag_element("preview")) {
            if (preview->get_text(text)) {
                resolve_text_into(data.preview_path);
            }
        }
        auto* const model = tag.find_tag_element("model");
        if (model != nullptr && !parse_model(*model)) {
            return false;
        }
        parse_description_children(tag);
        if (model == nullptr) {
            fail(MESSAGE_MISSING_MODEL);
            return false;
        }
        settle_flags(is_public);
        return true;
    }

    bool parse_scene_objects(XMLTagElement const& root) {
        auto scene_objects = root.tag_elements("sceneobject");
        auto const is_public = scene_objects.has_next();
        if (!is_public) {
            scene_objects = root.tag_elements("privatesceneobject");
        }
        auto processed = false;
        while (auto* const tag = scene_objects.next()) {
            if (processed) {
                warn_with_path("%s: Ignoring additional <sceneobject> tag");
                continue;
            }
            if (!parse_scene_object(*tag, is_public)) {
                return false;
            }
            processed = true;
        }
        if (!processed) {
            fail(MESSAGE_MISSING_SCENE_OBJECT);
        }
        return valid;
    }

    bool parse_document(engine::File* file) {
        file_path.assign(file->path());
        file_path.get_directory(directory);
        engine::XMLDocumentScope scope;
        auto const error = scope.document.load(file);
        if (error != nullptr) {
            job.add_load_error(error);
            return false;
        }
        auto* const root = scope.document.root.get();
        if (root == nullptr) {
            return false;
        }
        if (root->name != "root") {
            return false;
        }
        return parse_scene_objects(*root);
    }

    void finalize() {
        if ((data.flags & scene_object_flags::world_entity) != 0) {
            data.user_colors.clear();
        }
        if (data.model_path.text.empty()) {
            return;
        }
        auto& content_path = data.content_path;
        if (!content_path.text.empty()) {
            if (static_cast<std::uint8_t>(content_path.text[0]) == '/') {
                return;
            }
            resolved_path.assign(file_path);
            if (resolved_path.append_path(content_path)) {
                content_path.assign(resolved_path);
                return;
            }
        }
        data.model_path.get_directory(content_path);
    }
};
}

bool SceneObjectData::load(engine::JobState& job, engine::FilePath const& path, bool allow_skinning) {
    SceneObjectLoader loader{.data = *this, .job = job, .allow_skinning = allow_skinning};
    reset();
    auto const file = job.open_file(path, false);
    if (file == nullptr) {
        return false;
    }
    if (!loader.parse_document(file.get())) {
        return false;
    }
    loader.finalize();
    return true;
}

float SceneObjectData::random_noise() {
    return static_cast<float>(engine::random_fraction() * 2.0 + -1.0);
}

engine::Vector3<float> SceneObjectData::random_scale() const {
    engine::Vector3<float> scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    if ((flags & scene_object_flags::RANDOM_SCALE_X) != 0) {
        scale.x = random_scale_factor(random_noise(), random_scale_variation.x);
        if ((flags & scene_object_flags::UNIFORM_RANDOM_SCALE) != 0) {
            scale.y = scale.x;
            scale.z = scale.x;
            return scale;
        }
    } else if ((flags & (scene_object_flags::RANDOM_SCALE_Y | scene_object_flags::RANDOM_SCALE_Z)) == 0 || (flags & scene_object_flags::UNIFORM_RANDOM_SCALE) != 0) {
        return scale;
    }
    if ((flags & scene_object_flags::RANDOM_SCALE_Y) != 0) {
        scale.y = random_scale_factor(random_noise(), random_scale_variation.y);
    }
    if ((flags & scene_object_flags::RANDOM_SCALE_Z) != 0) {
        scale.z = random_scale_factor(random_noise(), random_scale_variation.z);
    }
    return scale;
}

namespace {
using engine::FaceList;

using engine::MeshBase;

using engine::StandardFaceList;

using engine::StandardMesh;

using engine::Vertex;

std::int32_t merge_vertices(StandardMesh* base, StandardMesh* lod) {
    auto const base_count = base->get_vertex_count();
    auto const lod_count = lod->get_vertex_count();
    base->resize_vertices(lod_count + base_count, 1);
    if (lod_count >= 1) {
        auto destination = static_cast<std::uint32_t>(base_count);
        for (std::int32_t index = 0; index != lod_count; ++index) {
            base->vertices[destination] = lod->vertices[index];
            ++destination;
        }
    }
    if (lod->attributes.begin() == lod->attributes.end()) {
        return base_count;
    }
    if (base->attributes.begin() == base->attributes.end()) {
        return base_count;
    }
    if (lod_count < 1) {
        return base_count;
    }
    std::uint32_t color = 0;
    auto const first_found = lod->get_vertex_attribute(engine::MeshAttributeType::packed_color, 0, 0, &color);
    if (first_found == 0) {
        return base_count;
    }
    if (base_count == 0) {
        return base_count;
    }
    auto const base_found = base->get_vertex_attribute(engine::MeshAttributeType::packed_color, 0, 0, &color);
    if (base_found == 0) {
        return base_count;
    }
    for (std::int32_t index = 0; index != lod_count; ++index) {
        auto const found = lod->get_vertex_attribute(engine::MeshAttributeType::packed_color, 0, index, &color);
        if (found == 0) {
            return base_count;
        }
        base->set_vertex_attribute(engine::MeshAttributeType::packed_color, 0, base_count + index, &color);
    }
    return base_count;
}

bool has_same_index_data(FaceList* lod_head, FaceList* base_tail) {
    if (lod_head == nullptr) {
        return false;
    }
    auto* const lod_container = dynamic_cast<StandardFaceList*>(lod_head);
    if (base_tail == nullptr) {
        return false;
    }
    auto* const base_container = dynamic_cast<StandardFaceList*>(base_tail);
    if (lod_container == nullptr) {
        return false;
    }
    if (base_container == nullptr) {
        return false;
    }
    auto const lod_count = lod_container->face_count();
    auto const base_count = base_container->face_count();
    if (lod_count != base_count) {
        return false;
    }
    return std::equal(lod_container->faces.begin(), lod_container->faces.begin() + lod_count, base_container->faces.begin(),
                      [](engine::StandardFace const& left, engine::StandardFace const& right) {
                          return left.material == right.material && left.vertices == right.vertices;
                      });
}

void append_lod_node(FaceList* tail, FaceList* lod_head, std::int32_t offset, bool apply_fade, float minimum_distance, float maximum_distance) {
    auto node = std::make_unique<StandardFaceList>();
    auto const entry_count = lod_head->face_count();
    node->resize_faces(entry_count, true);
    for (std::int32_t index = 0; index < entry_count; ++index) {
        auto* const destination = node->face(index);
        auto const* const source = lod_head->face(index);
        *destination = *source;
        auto const unsigned_offset = static_cast<std::uint32_t>(offset);
        destination->vertices[0] = static_cast<std::int32_t>(static_cast<std::uint32_t>(destination->vertices[0]) + unsigned_offset);
        destination->vertices[1] = static_cast<std::int32_t>(static_cast<std::uint32_t>(destination->vertices[1]) + unsigned_offset);
        destination->vertices[2] = static_cast<std::int32_t>(static_cast<std::uint32_t>(destination->vertices[2]) + unsigned_offset);
    }
    for (auto const& strip : lod_head->strips) {
        node->add_strip(strip.material.get(), strip.vertex_count, strip.vertices.data(), offset);
    }
    tail->next = std::move(node);
    tail->distance = minimum_distance;
    if (apply_fade) {
        tail->set_fade(true, maximum_distance);
    }
}
}

void SceneObjectData::merge_into_base_mesh(StandardMesh* lod, MeshBase* base_mesh, bool apply_fade, float minimum_distance, float maximum_distance) {
    auto* const base = base_mesh->as_standard_mesh();
    if (base == nullptr) {
        return;
    }
    auto const base_vertices = base->get_vertex_count();
    auto const lod_vertices = lod->get_vertex_count();
    auto identical = false;
    if (base_vertices == lod_vertices) {
        identical = std::memcmp(base->vertices.data(), lod->vertices.data(), static_cast<std::size_t>(static_cast<std::int64_t>(base_vertices)) * sizeof(Vertex)) == 0;
    }
    auto* tail = base->node_container();
    while (tail->next != nullptr) {
        tail = tail->next.get();
    }
    std::int32_t offset = 0;
    if (!identical) {
        offset = merge_vertices(base, lod);
    }
    auto* const lod_head = lod->node_container();
    if (identical) {
        if (has_same_index_data(lod_head, tail)) {
            engine::log_verbose("Has same index data: %s\n", lod->name.c_str());
            return;
        }
    }
    append_lod_node(tail, lod_head, offset, apply_fade, minimum_distance, maximum_distance);
    base->invalidate(engine::MeshInvalidationFlag::geometry | engine::MeshInvalidationFlag::faces | engine::MeshInvalidationFlag::materials);
}

void SceneObjectData::link_lod_model(SceneObjectLod const* entry, engine::Model* lod_model, engine::Model* base_model, bool, bool apply_fade,
                                     float minimum_distance, float maximum_distance) {
    auto const* const path = &entry->path;
    {
        std::vector<engine::IntrusivePointer<engine::RefObject>> references;
        auto const model_count = static_cast<std::int32_t>(lod_model->material_count());
        for (std::int32_t index = 0; index < model_count; ++index) {
            auto reference = lod_model->material_reference(index);
            references.emplace_back(std::move(reference));
        }
        for (auto const& held : references) {
            auto* const material = static_cast<engine::Material*>(held.get());
            if (files.find(material->name) == files.end()) {
                continue;
            }
            auto const donor_count = static_cast<std::int32_t>(base_model->material_count());
            for (std::int32_t index = 0; index < donor_count; ++index) {
                auto* const candidate = base_model->material_at(index);
                if (!candidate->matches(*material)) {
                    continue;
                }
                lod_model->replace_material(held.get(), candidate, false);
                break;
            }
        }
    }
    auto const material_total = static_cast<std::int32_t>(lod_model->material_count());
    for (std::int32_t index = 0; index < material_total; ++index) {
        base_model->add_material(lod_model->material_at(index), false);
    }
    auto const lod_mesh_count = static_cast<std::int32_t>(lod_model->mesh_count());
    for (std::int32_t lod_index = 0; lod_index < lod_mesh_count; ++lod_index) {
        auto const lod_reference = lod_model->mesh_reference(lod_index);
        auto* const lod = lod_reference->as_standard_mesh();
        if (lod == nullptr) {
            continue;
        }
        auto const* const lod_name = lod->name.c_str();
        auto const base_count = static_cast<std::int32_t>(base_model->mesh_count());
        auto found = false;
        if (base_count >= 1) {
            auto const name_match_required = lod_mesh_count != 1 || base_count > 1;
            for (std::int32_t base_index = 0; base_index < base_count; ++base_index) {
                auto const base_reference = base_model->mesh_reference(base_index);
                if (name_match_required && base_reference->name != lod_name) {
                    continue;
                }
                merge_into_base_mesh(lod, base_reference.get(), apply_fade, minimum_distance, maximum_distance);
                found = true;
                break;
            }
        }
        if (!found) {
            auto const object_names = model_object_names(path);
            std::string text;
            path->get_text(text);
            engine::log_warning(
                "%s: %s with the name '%s' is not also present in base LOD file. These %s cannot be linked with the base LOD and will therefore be skipped.\n",
                text.c_str(), object_names.singular, lod_name, object_names.plural);
        }
    }
    base_model->remove_unused_materials();
}

namespace {
constexpr std::size_t MAXIMUM_USER_TEXTURES = 16;

void write_light_source(SceneObjectLightSource const& light_source, engine::XMLTagElement* tag, engine::FilePath const& base_directory,
                        engine::FilePath& relative_path) {
    auto* const light_tag = tag->add_tag_element("lightsource");
    light_tag->add_double_attribute("range", light_source.range);
    light_tag->add_double_attribute("intensity", light_source.intensity);
    if (light_source.is_spot == 1) {
        light_tag->add_attribute_text("type", "spot");
        light_tag->add_double_attribute("spotcutoff", light_source.spot_cutoff);
        light_tag->add_double_attribute("spotexponent", light_source.spot_exponent);
        light_tag->add_tag_element("direction")->add_vector3_attributes(light_source.direction);
        light_tag->add_tag_element("upvector")->add_vector3_attributes(light_source.up_vector);
        if (!light_source.cookie_texture_path.text.empty()) {
            base_directory.relative_path_via_original(light_source.cookie_texture_path, relative_path);
            light_tag->add_tag_element("customcookietexturepath")->add_text(relative_path.text);
        }
    } else {
        light_tag->add_attribute_text("type", "point");
    }
    if (light_source.effects_only != 0) {
        light_tag->add_bool_attribute("effectsonly", true);
    }
    if (light_source.from_model != 0) {
        light_tag->add_bool_attribute("frommodel", true);
    }
    if (!light_source.name.empty()) {
        light_tag->add_tag_element("name")->add_text_characters(light_source.name.c_str());
    }
    if (!light_source.parent.empty()) {
        light_tag->add_tag_element("parent")->add_text(light_source.parent);
    }
    light_tag->add_tag_element("position")->add_vector3_attributes(light_source.position);
    light_tag->add_color_tag("color", false, light_source.color.channels);
    if (light_source.halo_visible != 0) {
        auto* const halo_tag = light_tag->add_tag_element("halo");
        halo_tag->add_double_attribute("zoffset", light_source.halo_z_offset);
        halo_tag->add_double_attribute("intensity", light_source.halo_intensity);
        halo_tag->add_double_attribute("size", light_source.halo_size);
    }
    if (light_source.has_volume != 0) {
        auto* const volume_tag = light_tag->add_tag_element("volume");
        volume_tag->add_double_attribute("range", light_source.volume_range);
        volume_tag->add_double_attribute("intensity", light_source.volume_intensity);
        volume_tag->add_double_attribute("size", light_source.volume_size);
    }
    if (light_source.has_shadow != 0) {
        light_tag->add_tag_element("shadow");
    }
}
}

void SceneObjectData::add_flag_parameter(engine::XMLTagElement* tag, char const* parameter_name, bool value) {
    tag->add_tag_element("param")->add_bool_attribute(parameter_name, value);
}

void SceneObjectData::add_value_parameter(engine::XMLTagElement* tag, char const* parameter_name, float value) {
    tag->add_tag_element("param")->add_double_attribute(parameter_name, value);
}

void SceneObjectData::add_fade_distance_factor(engine::XMLTagElement* tag, float factor) const {
    if ((flags & scene_object_flags::LOD_FADING_OUT_DIRECT) == 0) {
        return;
    }
    if (factor == 0.3f) {
        return;
    }
    tag->add_double_attribute("fadedistancefactor", factor);
}

void SceneObjectData::write_lods(engine::XMLTagElement* model, engine::FilePath const& base_directory, engine::FilePath& relative_path) const {
    for (auto const& lod : lods) {
        if (lod.path.text.empty()) {
            continue;
        }
        base_directory.relative_path_via_original(lod.path, relative_path);
        auto* const lod_tag = model->add_tag_element("lod");
        lod_tag->add_attribute("path", relative_path.text);
        lod_tag->add_double_attribute("distance", lod.distance);
        add_fade_distance_factor(lod_tag, lod.fade_distance_factor);
    }
}

void SceneObjectData::write_clips(engine::XMLTagElement* model) const {
    for (auto const& clip : clips) {
        auto* const clip_tag = model->add_tag_element("clip");
        if (clip.whole_model == 0) {
            clip_tag->add_attribute("mesh", clip.mesh);
        }
        clip_tag->add_double_attribute("distance", clip.distance);
        add_fade_distance_factor(clip_tag, clip.fade_distance_factor);
    }
}

void SceneObjectData::write_texts(engine::XMLTagElement* tag, engine::FilePath const& base_directory, engine::FilePath& relative_path) const {
    if (!description.empty()) {
        tag->add_tag_element("description")->add_text(description);
    }
    if (!default_instance_name.empty()) {
        tag->add_tag_element("defaultinstancename")->add_text(default_instance_name);
    }
    if (!unique_identifier.empty()) {
        tag->add_tag_element("uniqueidentifier")->add_text(unique_identifier);
    }
    if (!preview_path.text.empty()) {
        base_directory.relative_path_via_original(preview_path, relative_path);
        tag->add_tag_with_text_string("preview", relative_path.text);
    }
}

void SceneObjectData::write_base_transform(engine::XMLTagElement* tag) const {
    if (base_offset.x != 0.0f) {
        add_value_parameter(tag, "baseoffsetx", base_offset.x);
    }
    if (base_offset.y != 0.0f) {
        add_value_parameter(tag, "baseoffsety", base_offset.y);
    }
    if (base_offset.z != 0.0f) {
        add_value_parameter(tag, "baseoffsetz", base_offset.z);
    }
}

void SceneObjectData::write_base_rotation_and_scale(engine::XMLTagElement* tag) const {
    auto const flags = this->flags;
    if ((flags & scene_object_flags::HIDE_ROTATION) != 0) {
        add_flag_parameter(tag, "hiderot", true);
    }
    if ((flags & scene_object_flags::ALLOW_ROTATION) == 0) {
        add_flag_parameter(tag, "allowrot", false);
    }
    if ((flags & scene_object_flags::ALLOW_SCALE) == 0) {
        add_flag_parameter(tag, "allowscale", false);
    }
    if ((flags & (scene_object_flags::ALLOW_SCALE | scene_object_flags::CUSTOM_UNIFORM_SCALE)) ==
        (scene_object_flags::ALLOW_SCALE | scene_object_flags::CUSTOM_UNIFORM_SCALE)) {
        add_flag_parameter(tag, "customuniformscale", true);
    }
    if ((flags & (scene_object_flags::ALLOW_SCALE | scene_object_flags::FORCE_UNIFORM_SCALE)) ==
        (scene_object_flags::ALLOW_SCALE | scene_object_flags::FORCE_UNIFORM_SCALE)) {
        add_flag_parameter(tag, "forceuniformscale", true);
    }
    if ((flags & scene_object_flags::use_mesh_origin_as_pivot) != 0) {
        add_flag_parameter(tag, "usemeshoriginaspivot", true);
    }
    if (base_rotation.x != 0.0f) {
        add_value_parameter(tag, "baserotx", base_rotation.x);
    }
    if (base_rotation.y != 0.0f) {
        add_value_parameter(tag, "baseroty", base_rotation.y);
    }
    if (base_rotation.z != 0.0f) {
        add_value_parameter(tag, "baserotz", base_rotation.z);
    }
}

void SceneObjectData::write_random_rotation(engine::XMLTagElement* tag) const {
    if ((flags & scene_object_flags::RANDOM_ROTATION_X) != 0) {
        add_flag_parameter(tag, "randomrotx", true);
        add_value_parameter(tag, "randomrotvariationx", random_rotation_variation.x);
    }
    if ((flags & scene_object_flags::RANDOM_ROTATION_Y) != 0) {
        add_flag_parameter(tag, "randomroty", true);
        add_value_parameter(tag, "randomrotvariationy", random_rotation_variation.y);
    }
    if ((flags & scene_object_flags::RANDOM_ROTATION_Z) != 0) {
        add_flag_parameter(tag, "randomrotz", true);
        add_value_parameter(tag, "randomrotvariationz", random_rotation_variation.z);
    }
}

void SceneObjectData::write_scale_and_random_scale(engine::XMLTagElement* tag) const {
    if (base_scale.x != 1.0f) {
        add_value_parameter(tag, "basescalex", base_scale.x);
    }
    if (base_scale.y != 1.0f) {
        add_value_parameter(tag, "basescaley", base_scale.y);
    }
    if (base_scale.z != 1.0f) {
        add_value_parameter(tag, "basescalez", base_scale.z);
    }
    if ((flags & scene_object_flags::UNIFORM_RANDOM_SCALE) != 0) {
        add_flag_parameter(tag, "uniformrandomscale", true);
    }
    if ((flags & scene_object_flags::RANDOM_SCALE_X) != 0) {
        add_flag_parameter(tag, "randomscalex", true);
        add_value_parameter(tag, "randomscalevariationx", random_scale_variation.x);
    }
    if ((flags & scene_object_flags::RANDOM_SCALE_Y) != 0) {
        add_flag_parameter(tag, "randomscaley", true);
        add_value_parameter(tag, "randomscalevariationy", random_scale_variation.y);
    }
    if ((flags & scene_object_flags::RANDOM_SCALE_Z) != 0) {
        add_flag_parameter(tag, "randomscalez", true);
        add_value_parameter(tag, "randomscalevariationz", random_scale_variation.z);
    }
}

void SceneObjectData::write_behavior_flags(engine::XMLTagElement* tag) const {
    auto const flags = this->flags;
    if ((flags & scene_object_flags::LOCK_ON_TERRAIN) != 0) {
        add_flag_parameter(tag, "lockonterrain", true);
    }
    if ((flags & scene_object_flags::ADJUST_TERRAIN_SLOPE) != 0) {
        add_flag_parameter(tag, "adjustterrainslope", true);
    }
    if ((flags & scene_object_flags::world_entity) != 0) {
        add_flag_parameter(tag, "worldentity", true);
    } else if ((flags & scene_object_flags::LOD_FADING) != 0) {
        add_flag_parameter(tag, "lodfading", true);
        if ((flags & scene_object_flags::LOD_FADING_OUT_DIRECT) != 0) {
            add_flag_parameter(tag, "lodfadingoutdirect", true);
        }
    }
    if ((flags & (scene_object_flags::PLAY_KEYFRAME_LOOP | scene_object_flags::world_entity)) == scene_object_flags::PLAY_KEYFRAME_LOOP) {
        add_flag_parameter(tag, "playkeyframeloop", true);
    }
    if ((flags & scene_object_flags::skinning) != 0 && (flags & scene_object_flags::world_entity) == 0 && developer_mode()) {
        add_flag_parameter(tag, "skinning", true);
    }
    if ((flags & (scene_object_flags::PLAY_KEYFRAME_LOOP | scene_object_flags::RANDOM_KEYFRAME_START | scene_object_flags::world_entity)) == (scene_object_flags::PLAY_KEYFRAME_LOOP | scene_object_flags::RANDOM_KEYFRAME_START)) {
        add_flag_parameter(tag, "randomkeyframestart", true);
    }
    if ((flags & scene_object_flags::FORCE_3DS_SMOOTHING) != 0) {
        add_flag_parameter(tag, "force3dssmoothing", true);
    }
    if ((flags & scene_object_flags::AUTOPLANT) != 0 && autoplant_spacing_distance > 0.0f) {
        add_flag_parameter(tag, "autoplant", true);
        add_value_parameter(tag, "autoplantspacingdist", autoplant_spacing_distance);
        add_value_parameter(tag, "autoplantspacingjitter", autoplant_spacing_jitter);
        add_value_parameter(tag, "autoplantmaxdistvariation", autoplant_max_distance_variation);
    }
}

void SceneObjectData::write_user_colors(engine::XMLTagElement* tag) const {
    for (auto const& user_color : user_colors) {
        auto* const color_tag = tag->add_tag_element("usercolor");
        color_tag->add_tag_with_text_string("label", user_color.label);
        color_tag->add_tag_with_int32("index", user_color.slot);
        if (!user_color.light_sources.empty()) {
            color_tag->add_tag_with_text_string("lightsources", user_color.light_sources);
        }
        color_tag->add_color_tag("defaultcolor", false, user_color.default_color.channels);
    }
}

SceneObjectUserColor const* SceneObjectData::user_color(std::int32_t slot) const {
    if (static_cast<std::size_t>(slot) < user_colors.size() && user_colors[static_cast<std::size_t>(slot)].slot == slot) {
        return &user_colors[static_cast<std::size_t>(slot)];
    }
    auto const found = std::ranges::lower_bound(user_colors, slot, std::less{}, &SceneObjectUserColor::slot);
    if (found == user_colors.end() || found->slot != slot) {
        return nullptr;
    }
    return &*found;
}

SceneObjectUserColor* SceneObjectData::user_color(std::int32_t slot) {
    return const_cast<SceneObjectUserColor*>(std::as_const(*this).user_color(slot));
}

SceneObjectUserColor* SceneObjectData::add_user_color(std::int32_t slot) {
    if (static_cast<std::uint32_t>(slot) >= USER_COLOR_COUNT || user_color(slot) != nullptr) {
        return nullptr;
    }
    user_colors.push_back({.slot = slot});
    std::ranges::sort(user_colors, std::less{}, &SceneObjectUserColor::slot);
    auto* const added = user_color(slot);
    ASSERT(added != nullptr);
    return added;
}

void SceneObjectData::assign_user_color(std::int32_t slot, SceneObjectUserColor const& color) {
    for (auto& user_color : user_colors) {
        if (user_color.slot == slot) {
            user_color = color;
            user_color.slot = slot;
        }
    }
}

bool SceneObjectData::remove_user_color(std::int32_t slot) {
    return std::erase_if(user_colors, [slot](SceneObjectUserColor const& user_color) { return user_color.slot == slot; }) != 0;
}

void SceneObjectData::write_user_textures(engine::XMLTagElement* tag, engine::FilePath const& base_directory, engine::FilePath& relative_path) const {
    std::size_t written = 0;
    for (auto const& slot : user_texture_slots) {
        if (!slot.label.empty() && !slot.path.text.empty()) {
            auto* const texture_tag = tag->add_tag_element("usertexture");
            texture_tag->add_tag_with_text_string("label", slot.label);
            texture_tag->add_tag_with_text_string("description", slot.description);
            texture_tag->add_relative_path_tag("defaultpath", base_directory, slot.path, relative_path);
            ++written;
        }
        if (&slot == &user_texture_slots.back()) {
            break;
        }
        if (written == MAXIMUM_USER_TEXTURES) {
            break;
        }
    }
}

bool SceneObjectData::save(engine::JobState& job, engine::FilePath const& path) {
    engine::FilePath relative_path;
    engine::FilePath base_directory;
    path.get_directory(base_directory);
    auto const file = engine::open_normal_file(path);
    if (file == nullptr) {
        return false;
    }
    engine::XMLDocumentScope scope;
    auto& document = scope.document;
    document.latin1 = false;
    auto* const root = document.create_root("root");
    auto* const tag = root->add_tag_element((flags & scene_object_flags::PRIVATE_OBJECT) == 0 ? "sceneobject" : "privatesceneobject");
    auto* const model = tag->add_tag_element("model");
    base_directory.relative_path_via_original(model_path, relative_path);
    model->add_attribute("path", relative_path.text);
    engine::FilePath model_directory;
    model_path.get_directory(model_directory);
    if (!content_path.text.empty() && content_path.text != model_directory.text) {
        base_directory.relative_path_via_original(content_path, relative_path);
        model->add_tag_element("content")->add_text(relative_path.text);
    }
    write_lods(model, base_directory, relative_path);
    write_clips(model);
    write_texts(tag, base_directory, relative_path);
    write_base_transform(tag);
    write_base_rotation_and_scale(tag);
    write_random_rotation(tag);
    write_scale_and_random_scale(tag);
    write_behavior_flags(tag);
    if ((flags & scene_object_flags::world_entity) == 0) {
        write_user_colors(tag);
        write_user_textures(tag, base_directory, relative_path);
        scripts.save(job, tag, base_directory);
    }
    for (auto const& [name, file_path] : files) {
        auto* const material_tag = tag->add_tag_element("materialpath");
        material_tag->add_attribute("name", name);
        base_directory.relative_path_via_original(file_path, relative_path);
        material_tag->add_text(relative_path.text);
    }
    for (auto const& light_source : light_sources) {
        write_light_source(light_source, tag, base_directory, relative_path);
    }
    if (top_view != nullptr) {
        auto* const sprite_tag = tag->add_tag_element("sprite");
        sprite_tag->add_bool_attribute("withtopview", top_view->enabled);
        if (top_view->enabled) {
            sprite_tag->add_double_attribute("topviewanglelimit", top_view->angle_limit);
        }
    }
    document.format("  ");
    auto error = document.save(file.get());
    auto const saved = error == nullptr;
    if (!saved) {
        job.add_error_object("Cannot save scene object", error);
        error.reset();
    }
    return saved;
}

void SceneObjectData::compact() {
    model_path.text.shrink_to_fit();
    content_path.text.shrink_to_fit();
    description.shrink_to_fit();
    default_instance_name.shrink_to_fit();
    preview_path.text.shrink_to_fit();
    lods.shrink_to_fit();
    for (auto& entry : lods) {
        entry.path.text.shrink_to_fit();
    }
    clips.shrink_to_fit();
    for (auto& entry : clips) {
        entry.mesh.shrink_to_fit();
    }
    light_sources.shrink_to_fit();
    for (auto& entry : light_sources) {
        entry.shrink_to_fit();
    }
    for (auto& pair : user_colors) {
        pair.shrink_to_fit();
    }
    scripts.shrink_to_fit();
}
}
