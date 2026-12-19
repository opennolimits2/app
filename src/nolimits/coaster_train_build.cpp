#include "nolimits/coaster.hpp"

#include "engine/allege.hpp"
#include "engine/engine_textures.hpp"
#include "engine/file.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/final_render_model_flags.hpp"
#include "nolimits/final_render_model_loading.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/section_device_meshes.hpp"
#include "nolimits/track_segment_build.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/option_names.hpp"
#include "nolimits/slot_module_lists.hpp"
#include "nolimits/slot_decal.hpp"
#include "nolimits/train.hpp"
#include "nolimits/car_setup.hpp"
#include "nolimits/train_slot.hpp"
#include "nolimits/train_setup.hpp"
#include "nolimits/warning_flag_scope.hpp"
#include "nolimits/gear.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr std::size_t WHEEL_COUNT = 4;
constexpr engine::TextureFlag wheel_texture_flags = engine::TextureFlag::srgb | engine::TextureFlag::srgb_scaling | engine::TextureFlag::mipmaps;
constexpr std::uint32_t MAXIMUM_SLOT_NUMBER = 0x20;

std::uint64_t signed_total(std::uint64_t count) {
    return static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(count)));
}

void assign_style_entries(std::vector<StylePathEntry>& destination, std::vector<IndividualCarEntry> const& source) {
    if (source.empty()) {
        return;
    }
    destination.clear();
    for (auto const& entry : source) {
        destination.push_back({.path = entry.path, .index = static_cast<std::int32_t>(entry.value)});
    }
}

struct RollThingBuild {
    CoasterIntern* intern;
    engine::JobState* job_state;
    PathTable* table;
    CoasterStyle const* style;
    TrainSlot const* slot;
    CoasterStyleSettings* base_settings;
    CoasterStyleSettings* roll_thing_settings;
    engine::FilePath* resolved_path;
    FinalRenderModelFlags const* flags;
};

void build_roll_thing_objects(RollThingBuild const& build, RollThing* roll_thing, SlotModuleLists const& lists) {
    auto const* const style = build.style;
    for (auto const& module : lists.modules) {
        auto const slot_index = static_cast<std::int64_t>(static_cast<std::int16_t>(roll_thing->car_index));
        build.roll_thing_settings->assign(*build.base_settings);
        auto const slot_number = static_cast<std::uint32_t>(slot_index);
        if (slot_number <= MAXIMUM_SLOT_NUMBER) {
            auto const& setup = build.slot->cars[slot_number];
            assign_style_entries(build.roll_thing_settings->entries, setup.entries);
            build.roll_thing_settings->apply_car_colors(setup);
        }
        build.resolved_path->assign(module.path);
        if (!build.resolved_path->is_absolute_or_protocol()) {
            build.resolved_path->assign(style->data_folder);
            build.resolved_path->append_path(module.path);
        }
        resolve_model_file_path(build.resolved_path, true);
        ModuleEntry entry = module;
        entry.new_specular = style->new_specular;
        auto const object = build.intern->build_model_render_object(build.job_state, build.table, build.resolved_path, build.roll_thing_settings,
                                                                    &entry, build.flags);
        if (object.get() != nullptr) {
            roll_thing->add_rendered_object(static_cast<engine::GameObject*>(object.get()), &module.transform);
        }
        for (auto const& decal : module.decals) {
            auto const entity = decal.build_attachment_entity(build.job_state, build.table, &style->data_folder);
            if (entity.get() != nullptr) {
                auto const transform = module.transform * decal.transform;
                roll_thing->add_rendered_object(static_cast<engine::GameObject*>(entity.get()), &transform);
            }
        }
    }
    for (auto const& decal : lists.decals) {
        auto const entity = decal.build_attachment_entity(build.job_state, build.table, &style->data_folder);
        if (entity.get() != nullptr) {
            roll_thing->add_rendered_object(static_cast<engine::GameObject*>(entity.get()), &decal.transform);
        }
    }
    roll_thing->shrink_rendered_objects();
}

template <auto load_modules, bool checked, typename Object>
void build_roll_things(RollThingBuild const& build, OptionNames const* options, std::vector<std::shared_ptr<Object>> const& entries,
                       SlotModuleLists& lists) {
    auto const count = static_cast<std::uint64_t>(entries.size());
    auto step = build.job_state->begin_progress_step(signed_total(count));
    if (static_cast<std::int32_t>(count) < 1) {
        return;
    }
    for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
        step.set(1, nullptr);
        if constexpr (checked) {
            ASSERT_VECTOR_INDEX(index, entries.size());
        }
        auto* const object = entries[index].get();
        lists = (build.style->*load_modules)(build.job_state, options, static_cast<std::int32_t>(index), static_cast<std::int32_t>(count));
        build_roll_thing_objects(build, object, lists);
    }
}
}

void CoasterStyle::resolve_wheel_paths(std::array<engine::FilePath, WHEEL_COUNT>& wheel_paths, engine::FilePath& resolved_path) const {
    for (std::size_t index = 0; index != WHEEL_COUNT; ++index) {
        auto const& wheel = train_shape.wheel_objects[index];
        auto& path = wheel_paths[index];
        if (wheel.text.empty()) {
            path.assign(data_folder);
            std::array<char, 0x14> wheel_name;
            std::snprintf(wheel_name.data(), wheel_name.size(), "wheel%c", static_cast<int>(0x61 + index));
            path.append_component(wheel_name.data());
        } else if (wheel.is_absolute_or_protocol()) {
            path.assign(wheel);
        } else {
            path.assign(data_folder);
            path.append_path(wheel);
        }
        std::string extension;
        path.get_extension(extension);
        if (extension.empty()) {
            resolved_path.assign(path);
            resolved_path.append(".png");
            if (engine::File::path_exists(resolved_path)) {
                path.assign(resolved_path);
            } else {
                path.append(".jpg");
            }
        }
        if (!engine::File::path_exists(path)) {
            for (auto cleared = index; cleared != WHEEL_COUNT; ++cleared) {
                wheel_paths[cleared].clear();
            }
            return;
        }
    }
}

void NLTrain::load_wheel_textures(engine::JobState* job_state, std::array<engine::FilePath, 4> const& wheel_paths) {
    for (std::size_t wheel_index = 0; wheel_index != WHEEL_COUNT; ++wheel_index) {
        std::shared_ptr<engine::Texture> texture;
        auto const& path = wheel_paths[wheel_index];
        if (!path.text.empty()) {
            WarningFlagScope const warning_scope(job_state->content().errors_as_warnings);
            auto flags = wheel_texture_flags;
            texture = engine::load_texture(*job_state, path, engine::PixelFormat::rgbx8, &flags, nullptr);
        }
        if (texture.get() == nullptr) {
            texture = engine::white_texture();
        }
        if (texture.get() != nullptr) {
            set_wheel_texture(static_cast<std::uint32_t>(wheel_index), texture);
        }
    }
}

void CoasterIntern::build_train(engine::JobState* job_state, PathTable* table, std::int32_t train_index, NLTrain* train) {
    auto* const coaster = owner_coaster;
    auto* const style = coaster->style.get();
    CoasterStyleSettings base_settings;
    CoasterStyleSettings roll_thing_settings;
    SlotModuleLists lists;
    engine::FilePath resolved_path;
    std::array<engine::FilePath, WHEEL_COUNT> wheel_paths;
    base_settings.assign(coaster->style_settings);
    base_settings.path.assign(style->car_textures);
    auto const* const slot = coaster->train_setup().trains.data() + static_cast<std::int64_t>(train_index);
    assign_style_entries(base_settings.entries, slot->train_setup.entries);
    base_settings.apply_car_colors(slot->train_setup);
    style->resolve_wheel_paths(wheel_paths, resolved_path);
    train->load_wheel_textures(job_state, wheel_paths);
    OptionNames options;
    coaster->collect_options(&options);
    FinalRenderModelFlags const flags = {
        .train_model = false,
        .sky_light_varies = false,
        .new_specular = false,
        .insert_missing_materials = false,
        .ties_without_color_map = false,
        .ties_as_flat_color = false,
        .accent_materials = style->train_shape.has_accent_color,
        .second_accent_materials = style->train_shape.has_second_accent_color,
        .floor_materials = style->train_shape.has_floor_color,
        .chassis_materials = style->train_shape.has_chassis_color,
        .nylon_materials = style->train_shape.has_wheel_color,
        .second_wheel_materials = style->train_shape.has_second_wheel_color,
        .diffuse_color_blend_materials = style->train_shape.has_blend_diffuse_color,
    };
    auto outer_step = job_state->begin_progress_step(2);
    outer_step.set(1, nullptr);
    RollThingBuild const build = {
        .intern = this,
        .job_state = job_state,
        .table = table,
        .style = style,
        .slot = slot,
        .base_settings = &base_settings,
        .roll_thing_settings = &roll_thing_settings,
        .resolved_path = &resolved_path,
        .flags = &flags,
    };
    build_roll_things<&CoasterStyle::load_car_modules, true>(build, &options, train->cars, lists);
    outer_step.set(1, nullptr);
    build_roll_things<&CoasterStyle::load_gear_modules, false>(build, &options, train->gears, lists);
}
}
