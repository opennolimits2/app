#include "engine/shader_program.hpp"

#include "engine/allege.hpp"
#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/job_state.hpp"
#include "engine/runtime_exception.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
namespace {
constexpr auto DEFAULT_HEIGHT_SCALE = 2.2f;

constexpr auto DEFAULT_PARALLAX_SCALE = 0.25f;
}

void TexUnit::reset() {
    files.clear();
    source = TexUnitSource::none;
    tc_mod_stage_count = 0;
    source_value = 0;
    tc_gen_s = {};
    tc_gen_t = {};
    tc_gen = TcGen::base;
    for (auto& stage : tc_mod_stages) {
        stage.reset();
    }
    wrap_mode = WrapMode::standard;
    bump_mode = BumpMode::none;
    animation_frequency = 0;
    height_scale = DEFAULT_HEIGHT_SCALE;
    parallax_scale = DEFAULT_PARALLAX_SCALE;
    internal_format = TextureColorSpace::automatic;
    normal_map_channels = NormalMapChannels::rgb;
    texture_flags = 0;
}

void TexUnit::set_material_texture() {
    source = TexUnitSource::material_texture;
    source_value = 0;
    files.clear();
}

void TexUnit::set_map(FilePath const& path) {
    if (path.text.empty()) {
        Tools::intern_error("Empty path");
    }
    source = TexUnitSource::map;
    source_value = 0;
    files.resize(1);
    files[0].assign(path);
}

void TexUnit::set_map_sprite_lod(FilePath const& path) {
    if (path.text.empty()) {
        Tools::intern_error("Empty path");
    }
    source = TexUnitSource::map_sprite_lod;
    source_value = 0;
    files.resize(1);
    files[0].assign(path);
}

void TexUnit::set_animated_map(float frequency, std::vector<FilePath> const& paths) {
    source = TexUnitSource::animated_map;
    source_value = 0;
    animation_frequency = frequency;
    files = paths;
}

void TexUnit::set_color_map(std::int32_t color) {
    source = TexUnitSource::color_map;
    source_value = color;
    files.clear();
}

void TexUnit::set_forward_tex_coord() {
    source = TexUnitSource::forward_tex_coord;
    source_value = 0;
    files.clear();
}

void TexUnit::set_cube_map_file(FilePath const& path) {
    source = TexUnitSource::cube_map;
    source_value = 0;
    files.resize(1);
    files[0].assign(path);
}

void TexUnit::set_cube_map_faces(FilePath const& first, FilePath const& second, FilePath const& third, FilePath const& fourth,
                                 FilePath const& fifth, FilePath const& sixth) {
    source = TexUnitSource::cube_map;
    source_value = 0;
    files.resize(6);
    files[0].assign(first);
    files[1].assign(second);
    files[2].assign(third);
    files[3].assign(fourth);
    files[4].assign(fifth);
    files[5].assign(sixth);
}

void TexUnit::set_cube_map_files(std::vector<FilePath> const& paths) {
    source = TexUnitSource::cube_map;
    source_value = 0;
    files = paths;
}

void TexUnit::set_water_normal_map() {
    source = TexUnitSource::water_normal_map;
    source_value = 0;
    files.clear();
}

void TexUnit::set_entity(std::int32_t key) {
    source = TexUnitSource::entity;
    source_value = key;
    files.clear();
}

void TexUnit::set_texture_handle(std::int32_t handle) {
    source = TexUnitSource::texture_handle;
    source_value = handle;
    files.clear();
}

void TexUnit::set_engine_texture(std::int32_t texture) {
    source = TexUnitSource::engine_texture;
    source_value = texture;
    files.clear();
}

void TexUnit::set_engine_texture_with_files(std::int32_t texture) {
    source = TexUnitSource::engine_texture_with_files;
    source_value = texture;
}

void TexUnit::set_screen_depth() {
    source = TexUnitSource::screen_depth;
    source_value = 0;
    files.clear();
}

void TexUnit::set_bump_normal_gloss() {
    bump_mode = BumpMode::normal_gloss;
    height_scale = DEFAULT_HEIGHT_SCALE;
    parallax_scale = DEFAULT_PARALLAX_SCALE;
}

void TexUnit::set_bump_height_gloss(float scale) {
    bump_mode = BumpMode::height_gloss;
    height_scale = scale;
    parallax_scale = DEFAULT_PARALLAX_SCALE;
}

void TexUnit::set_bump_normal_with_parallax(float scale) {
    bump_mode = BumpMode::normal_with_parallax;
    height_scale = DEFAULT_HEIGHT_SCALE;
    parallax_scale = scale;
}

void TexUnit::set_tc_gen(TcGen generation) {
    tc_gen = generation;
    tc_gen_s = {};
    tc_gen_t = {};
}

void TexUnit::set_tc_gen_base() {
    tc_gen_s = {};
    tc_gen_t = {};
    tc_gen = TcGen::base;
}

AlphaType TexUnit::detected_alpha_type(JobState& job) const {
    auto type = AlphaType::opaque;
    if (files.empty()) {
        return type;
    }
    auto const& first = files[0];
    if (first.text.empty() || job.cached_alpha_type(first, &type) || job.is_failed_file(first)) {
        return type;
    }
    auto const bitmap = load_bitmap(job, first);
    if (bitmap.get() != nullptr) {
        type = bitmap->alpha_type();
        job.cache_alpha_type(first, type);
    }
    return type;
}

void TexUnit::set_tc_gen_lightmap_coord() {
    tc_gen = TcGen::lightmap_coord;
    tc_gen_s = {};
    tc_gen_t = {};
}

void TexUnit::set_tc_gen_environment() {
    tc_gen = TcGen::environment;
    tc_gen_s = {};
    tc_gen_t = {};
}

void TexUnit::set_tc_gen_normal() {
    tc_gen = TcGen::normal;
    tc_gen_s = {};
    tc_gen_t = {};
}

void TexUnit::set_tc_gen_vector(Vector3<float> const& s, Vector3<float> const& t) {
    tc_gen = TcGen::vector;
    tc_gen_s.x = s.x;
    tc_gen_s.y = s.y;
    tc_gen_s.z = s.z;
    tc_gen_t.x = t.x;
    tc_gen_t.y = t.y;
    tc_gen_t.z = t.z;
}

void TexUnit::set_tc_gen_world_position(Vector3<float> const& s, Vector3<float> const& t) {
    tc_gen = TcGen::world_position;
    tc_gen_s = s;
    tc_gen_t = t;
}

void TexUnit::set_tc_gen_color_map1() {
    tc_gen = TcGen::color_map1;
    tc_gen_s = {};
    tc_gen_t = {};
}

void TexUnit::get_tc_gen_s(Vector3<float>& s) const {
    s.x = tc_gen_s.x;
    s.y = tc_gen_s.y;
    s.z = tc_gen_s.z;
}

void TexUnit::get_tc_gen_t(Vector3<float>& t) const {
    t.x = tc_gen_t.x;
    t.y = tc_gen_t.y;
    t.z = tc_gen_t.z;
}

TcModStage* TexUnit::tc_mod_stage(std::int32_t index) {
    ASSERT(index >= 0 && static_cast<std::uint32_t>(index) < tc_mod_stage_count);
    return &tc_mod_stages[static_cast<std::uint32_t>(index)];
}

TcModStage* TexUnit::add_tc_mod_stage() {
    auto index = tc_mod_stage_count;
    if (index == tc_mod_stages.size()) {
        throw_runtime_exception("too many tcmods");
    }
    tc_mod_stage_count = static_cast<std::uint8_t>(index + 1);
    return &tc_mod_stages[index];
}

void TexUnit::set_tc_mod_stage(std::int32_t index, TcModStage const& stage) {
    std::uint32_t slot = tc_mod_stage_count;
    if (static_cast<std::int32_t>(slot) == index) {
        if (slot == tc_mod_stages.size()) {
            throw_runtime_exception("too many tcmods");
        }
        tc_mod_stage_count = static_cast<std::uint8_t>(slot + 1);
    } else {
        ASSERT(index >= 0 && static_cast<std::int32_t>(slot) > index);
        slot = static_cast<std::uint32_t>(index);
    }
    tc_mod_stages[slot].copy_from(stage);
}

void TexUnit::remove_tc_mod_stage(std::int32_t index) {
    ASSERT(index >= 0 && static_cast<std::uint32_t>(index) < tc_mod_stage_count);
    for (auto position = static_cast<std::uint32_t>(index); position + 1 < tc_mod_stage_count; ++position) {
        tc_mod_stages[position].copy_from(tc_mod_stages[position + 1]);
    }
    tc_mod_stage_count = static_cast<std::uint8_t>(tc_mod_stage_count - 1);
}

void TexUnit::reset_tc_mod_stages() {
    for (std::size_t position = 0; position < tc_mod_stage_count; ++position) {
        tc_mod_stages[position].reset();
    }
    tc_mod_stage_count = 0;
}

void TexUnit::copy_fields_from(TexUnit const& other) {
    animation_frequency = other.animation_frequency;
    height_scale = other.height_scale;
    parallax_scale = other.parallax_scale;
    source_value = other.source_value;
    tc_gen_s = other.tc_gen_s;
    tc_gen_t = other.tc_gen_t;
    tc_gen = other.tc_gen;
    tc_mod_stages = other.tc_mod_stages;
    texture_flags = other.texture_flags;
    tc_mod_stage_count = other.tc_mod_stage_count;
    internal_format = other.internal_format;
    normal_map_channels = other.normal_map_channels;
    source = other.source;
    wrap_mode = other.wrap_mode;
    bump_mode = other.bump_mode;
}

bool TexUnit::differs(TexUnit const& other) const {
    if (source != other.source) {
        return true;
    }
    if (source_value != other.source_value) {
        return true;
    }
    if (animation_frequency != other.animation_frequency || height_scale != other.height_scale || parallax_scale != other.parallax_scale) {
        return true;
    }
    if (tc_mod_stage_count != other.tc_mod_stage_count || wrap_mode != other.wrap_mode || bump_mode != other.bump_mode) {
        return true;
    }
    if (texture_flags != other.texture_flags || internal_format != other.internal_format || normal_map_channels != other.normal_map_channels) {
        return true;
    }
    if (files.size() != other.files.size()) {
        return true;
    }
    for (std::size_t index = 0; index != files.size(); ++index) {
        if (files[index].text != other.files[index].text) {
            return true;
        }
    }
    if (tc_gen != other.tc_gen) {
        return true;
    }
    if (tc_gen_s.x != other.tc_gen_s.x || tc_gen_s.y != other.tc_gen_s.y || tc_gen_s.z != other.tc_gen_s.z) {
        return true;
    }
    if (tc_gen_t.x != other.tc_gen_t.x || tc_gen_t.y != other.tc_gen_t.y || tc_gen_t.z != other.tc_gen_t.z) {
        return true;
    }
    if (tc_mod_stage_count == 0) {
        return false;
    }
    if (tc_mod_stages[0].differs(other.tc_mod_stages[0])) {
        return true;
    }
    for (std::size_t index = 1; index < tc_mod_stage_count; ++index) {
        if (tc_mod_stages[index].differs(other.tc_mod_stages[index])) {
            return true;
        }
    }
    return false;
}
}
