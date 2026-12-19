#include "nolimits/final_render_station_building.hpp"

#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/matrix.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/control_panel_label.hpp"
#include "nolimits/station_platform_device.hpp"
#include "nolimits/scene_object_instance_arguments.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_control.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/script_value_storage.hpp"
#include "engine/scalar_math.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
using Frame = engine::Matrix4x3rm<float>;
using Labels = std::vector<ControlPanelLabel>;

constexpr std::int32_t scene_object_load_mode = 3;
constexpr std::uint32_t panel_render_flags = 0x10000;
constexpr std::size_t SPECIAL_TRACK_LABEL_LIMIT = 3;

constexpr auto LABEL_Y = 0.0015f;
constexpr auto COLUMN_A = -0.2975f;
constexpr auto COLUMN_B = -0.19250001f;
constexpr auto COLUMN_C = -0.42000002f;
constexpr auto COLUMN_E = -0.24500002f;
constexpr auto COLUMN_D = -0.07000002f;
constexpr auto BUTTON_DEPTH = -0.235f;
constexpr auto BUTTON_LABEL_DEPTH = -0.24f;
constexpr auto RESTRAINT_DEPTH = -0.09499999f;
constexpr auto RESTRAINT_LABEL_DEPTH = -0.099999994f;
constexpr auto GATE_DEPTH = 0.01000001f;
constexpr auto GATE_LABEL_DEPTH = 0.00500001f;
constexpr auto PLATFORM_DEPTH = 0.11500002f;
constexpr auto PLATFORM_LABEL_DEPTH = 0.110000014f;
constexpr auto DISPATCH_DEPTH = 0.18500002f;
constexpr auto DISPATCH_LABEL_DEPTH = 0.18000002f;
constexpr auto MAINTENANCE_DEPTH = -0.024999987f;
constexpr auto MODE_NAME_DEPTH = -0.029999986f;
constexpr auto SWITCH_SPACING = 0.07f;
constexpr auto GRID_START_X = 0.06999999f;
constexpr auto GRID_FORWARD_OFFSET = 0.07f;
constexpr auto GRID_BACKWARD_OFFSET = 0.14f;
constexpr auto TILT_ANGLE = engine::radians(25.0f);
constexpr auto RAISED_HEIGHT = 0.943f;

struct PanelPlacement {
    bool first_variant;
    float angle;
    float height;
    float depth;
};

PanelPlacement panel_placement(std::int32_t variant) {
    if (variant == 1) {
        return {.first_variant = false, .angle = TILT_ANGLE, .height = RAISED_HEIGHT, .depth = 0.0f};
    }
    if (variant == 2) {
        return {.first_variant = false, .angle = TILT_ANGLE, .height = 0.263f, .depth = 0.0f};
    }
    if (variant == 3) {
        return {.first_variant = false, .angle = 0.0f, .height = 0.0f, .depth = 0.015f};
    }
    return {.first_variant = true, .angle = TILT_ANGLE, .height = RAISED_HEIGHT, .depth = 0.0f};
}

struct PanelBuilder {
    engine::JobState* job_state;
    Park* park;
    Labels labels;

    ControlPanelLabel& add_object(engine::FilePath path, float x, float y, float z) {
        labels.push_back({.name = std::move(path), .position = {.x = x, .y = y, .z = z}});
        return labels.back();
    }

    ControlPanelLabel& add_button(engine::FilePath path, float x, float z, std::uint32_t color, std::uint32_t function_identifier) {
        auto& label = add_object(std::move(path), x, LABEL_Y, z);
        label.has_color = true;
        label.color = color;
        label.function_identifier = function_identifier;
        return label;
    }

    void add_text(std::uint32_t color, std::string const& name, std::string const& texture, float first, float second, float third) {
        labels.push_back(build_control_panel_label(job_state, park, color, &name, &texture, first, second, third));
    }
};

template <typename Element>
Element const& checked_element(std::vector<Element> const& elements, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, elements.size());
    return elements[index];
}

void set_script_parameter(SceneObjectInstance* instance, char const* name, ScriptParameterType type, auto&& fill) {
    std::string const parameter_name = name;
    auto const* const found = instance->scene_object->data.scripts.find_parameter(&parameter_name);
    if (found == nullptr || found->type != type) {
        return;
    }
    ScriptValueStorage parameter;
    fill(parameter.get());
    std::string const target_name = name;
    instance->set_script_parameter(&target_name, parameter.get());
}

void place_label(engine::JobState* job_state, Park* park, ControlPanelLabel const& label, NLSection* section, NLCoaster* coaster,
                 CoasterIntern* intern, Frame const* frame, Frame const& rotation, engine::JobProgressStep& step) {
    std::shared_ptr<NLSceneObject> scene_object;
    engine::IntrusivePointer<SceneObjectInstance> held_instance;
    std::int32_t load_result = 0;
    if (!label.name.text.empty()) {
        scene_object = park->load_scene_object(*job_state, label.name, scene_object_load_mode, nullptr, &load_result);
    } else {
        held_instance = label.instance;
    }
    step.set(1, nullptr);
    if (scene_object.get() == nullptr && held_instance == nullptr) {
        step.set(1, nullptr);
        return;
    }
    Frame matrix;
    if (label.placed_at_frame) {
        matrix = *frame;
    } else {
        matrix = *frame * rotation;
        matrix.translate_locally(label.position.x, label.position.y, label.position.z);
    }
    if (held_instance == nullptr) {
        SceneObjectInstanceArguments arguments;
        held_instance = scene_object.get()->create_instance(job_state, &arguments);
        if (held_instance == nullptr) {
            step.set(1, nullptr);
            return;
        }
    }
    auto* const instance = held_instance.get();
    if (label.has_color) {
        instance->set_user_color(0, true, label.color);
    }
    if (label.function_identifier != 0xffffffffU) {
        set_script_parameter(instance, "function", ScriptParameterType::int_value, [&](ScriptParameterValue* value) {
            value->integer_value = static_cast<std::int32_t>(label.function_identifier);
        });
    }
    set_script_parameter(instance, "station", ScriptParameterType::block_section, [&](ScriptParameterValue* value) {
        value->identifiers[0] = section->station_id.value;
        value->identifiers[1] = coaster->entity_id;
    });
    if (label.block_node != nullptr && label.block_node->section != nullptr) {
        auto const* const block_section = label.block_node->section;
        set_script_parameter(instance, "block", ScriptParameterType::block_section, [&](ScriptParameterValue* value) {
            value->identifiers[0] = block_section->station_id.value;
            value->identifiers[1] = coaster->entity_id;
        });
    }
    if (label.special_track != nullptr) {
        set_script_parameter(instance, "specialtrack", ScriptParameterType::special_track, [&](ScriptParameterValue* value) {
            value->identifiers[1] = coaster->entity_id;
            value->identifiers[2] = coaster->special_track_index(label.special_track);
        });
    }
    set_script_parameter(instance, "coaster", ScriptParameterType::coaster, [&](ScriptParameterValue* value) {
        value->identifiers[1] = coaster->entity_id;
    });
    engine::Vector3<float> rotation_angles;
    engine::Vector3<float> translation;
    engine::Vector3<float> scales;
    decompose_scene_object_matrix(matrix, rotation_angles, translation, scales);
    instance->set_translation(translation);
    instance->set_rotation(rotation_angles);
    std::uint32_t const render_flags = panel_render_flags;
    instance->set_render_flags(&render_flags);
    instance->update_transform(job_state);
    intern->add_scene_object_instance(instance);
    step.set(1, nullptr);
}
}

void build_station_control_panel(engine::JobState* job_state, NLSection* section, NLCoaster* coaster, CoasterIntern* intern, Frame const* frame,
                                 std::int32_t variant) {
    auto const placement = panel_placement(variant);
    auto panel_frame = *frame;
    panel_frame.translate_locally(0.0f, placement.height, placement.depth);
    intern->add_control_panel_frame(&panel_frame);
    auto* const park = coaster->park;
    PanelBuilder builder = {.job_state = job_state, .park = park, .labels = {}};
    Frame rotation;
    if (placement.angle == 0.0f) {
        rotation = Frame::identity();
    } else {
        rotation.set_rotation_around_x(placement.angle);
    }
    rotation.rows[0][3] = 0.0f;
    rotation.rows[1][3] = placement.height;
    rotation.rows[2][3] = placement.depth;
    auto const maintenance_guarded = coaster->operating_mode == OperatingMode::maintenance_guarded;
    std::string const no_text;
    auto const path = [](auto const& text) { return engine::FilePath(text); };
    if (placement.first_variant) {
        builder.add_object(path("intern:data/coaster/controlpanel/3d/panels/Empty Control Panel Desk.nl2sco"), 0.0f, 0.0f, 0.0f).placed_at_frame = true;
    }
    builder.add_object(path("base:data/coaster/controlpanel/3d/A-B Button Type 2.nl2sco"), 0.0f, LABEL_Y, BUTTON_DEPTH).function_identifier = 1;
    builder.add_text(0xff2121e1U, no_text, "estoplabel.png", 0.0f, 0.0f, BUTTON_LABEL_DEPTH);
    builder.add_object(path("base:data/coaster/controlpanel/3d/A-B Key Type 1.nl2sco"), COLUMN_C, LABEL_Y, BUTTON_DEPTH).function_identifier = 1;
    builder.add_text(0xff2121e1U, no_text, "resetlabel.png", COLUMN_C, 0.0f, BUTTON_LABEL_DEPTH);
    builder.add_object(path("base:data/coaster/controlpanel/3d/A-B Switch Type 1.nl2sco"), COLUMN_E, LABEL_Y, BUTTON_DEPTH).function_identifier = 1;
    builder.add_text(0xff121212U, no_text, "dispatchmodelabel.png", COLUMN_E, 0.0f, BUTTON_LABEL_DEPTH);
    builder.add_button(path("base:data/coaster/controlpanel/3d/A-B Button Type 1.nl2sco"), COLUMN_A, RESTRAINT_DEPTH, 0xff1980ffU, 6);
    builder.add_text(0xff128212U, no_text, "openrestraintslabel.png", COLUMN_A, 0.0f, RESTRAINT_LABEL_DEPTH);
    builder.add_button(path("base:data/coaster/controlpanel/3d/A-B Button Type 1.nl2sco"), COLUMN_B, RESTRAINT_DEPTH, 0xff64ff7aU, 5);
    builder.add_text(0xff128212U, no_text, "closerestraintslabel.png", COLUMN_B, 0.0f, RESTRAINT_LABEL_DEPTH);
    if (!section->settings.gates_disabled) {
        builder.add_button(path("base:data/coaster/controlpanel/3d/A-B Button Type 1.nl2sco"), COLUMN_A, GATE_DEPTH, 0xff1980ffU, 8);
        builder.add_text(0xff128212U, no_text, "opengateslabel.png", COLUMN_A, 0.0f, GATE_LABEL_DEPTH);
        builder.add_button(path("base:data/coaster/controlpanel/3d/A-B Button Type 1.nl2sco"), COLUMN_B, GATE_DEPTH, 0xff64ff7aU, 7);
        builder.add_text(0xff128212U, no_text, "closegateslabel.png", COLUMN_B, 0.0f, GATE_LABEL_DEPTH);
    }
    auto seat_depth = PLATFORM_LABEL_DEPTH;
    if (section->platform != nullptr && section->platform->is_required()) {
        builder.add_button(path("base:data/coaster/controlpanel/3d/A-B Button Type 1.nl2sco"), COLUMN_A, PLATFORM_DEPTH, 0xff1980ffU, 0xa);
        builder.add_text(0xff128212U, no_text, "engageplatformlabel.png", COLUMN_A, 0.0f, PLATFORM_LABEL_DEPTH);
        builder.add_button(path("base:data/coaster/controlpanel/3d/A-B Button Type 1.nl2sco"), COLUMN_B, PLATFORM_DEPTH, 0xff64ff7aU, 9);
        builder.add_text(0xff128212U, no_text, "disengageplatformlabel.png", COLUMN_B, 0.0f, PLATFORM_LABEL_DEPTH);
        seat_depth = 0.21500002f;
    }
    if (coaster->style->has_flyer_car_ride_control) {
        auto const seat_button_depth = seat_depth + 0.005f;
        builder.add_button(path("base:data/coaster/controlpanel/3d/A-B Button Type 1.nl2sco"), COLUMN_A, seat_button_depth, 0xff1980ffU, 0xc);
        builder.add_text(0xff128212U, no_text, "unlockseatslabel.png", COLUMN_A, 0.0f, seat_depth);
        builder.add_button(path("base:data/coaster/controlpanel/3d/A-B Button Type 1.nl2sco"), COLUMN_B, seat_button_depth, 0xff64ff7aU, 0xb);
        builder.add_text(0xff128212U, no_text, "lockseatslabel.png", COLUMN_B, 0.0f, seat_depth);
    }
    builder.add_button(path("base:data/coaster/controlpanel/3d/A-B Button Type 1.nl2sco"), COLUMN_C, DISPATCH_DEPTH, 0xff64ff7aU, 1);
    builder.add_text(0xff128212U, "Dispatch", no_text, COLUMN_C, 0.0f, DISPATCH_LABEL_DEPTH);
    builder.add_button(path("base:data/coaster/controlpanel/3d/A-B Button Type 1.nl2sco"), COLUMN_D, DISPATCH_DEPTH, 0xff64ff7aU, 1);
    builder.add_text(0xff128212U, "Dispatch", no_text, COLUMN_D, 0.0f, DISPATCH_LABEL_DEPTH);
    builder.add_button(path("base:data/coaster/controlpanel/3d/A-B Button Type 1.nl2sco"), COLUMN_C, RESTRAINT_DEPTH, 0xff64ff7aU, 2);
    builder.add_text(0xff0ae6e6U, maintenance_guarded ? "Automatic" : "Automatic Block", no_text, COLUMN_C, 0.0f, RESTRAINT_LABEL_DEPTH);
    if (maintenance_guarded) {
        builder.add_button(path("base:data/coaster/controlpanel/3d/A-B Button Type 1.nl2sco"), COLUMN_C, MAINTENANCE_DEPTH, 0xffff1919U, 4);
        builder.add_text(0xff0ae6e6U, "Maintenance", no_text, COLUMN_C, 0.0f, MODE_NAME_DEPTH);
    } else {
        builder.add_button(path("base:data/coaster/controlpanel/3d/A-B Button Type 1.nl2sco"), COLUMN_C, MAINTENANCE_DEPTH, 0xffff1919U, 3);
        builder.add_text(0xff0ae6e6U, "Manual Block", no_text, COLUMN_C, 0.0f, MODE_NAME_DEPTH);
    }
    auto const special_count = static_cast<std::uint32_t>(coaster->special_tracks.size());
    auto switch_x = 0.06999999f;
    if (special_count == 2) {
        switch_x = 0.10499999f;
    } else if (special_count == 1) {
        switch_x = 0.21f;
    }
    if (static_cast<std::int32_t>(special_count) >= 1) {
        std::size_t matched = 0;
        for (std::size_t index = 0;;) {
            auto* const track = checked_element(coaster->special_tracks, index).get();
            if (track->state_count() >= 2) {
                builder.add_text(0xff0ae6e6U, "Switch Left", no_text, switch_x, 0.0f, BUTTON_LABEL_DEPTH);
                builder.add_button(path("base:data/coaster/controlpanel/3d/A-B Button Type 1.nl2sco"), switch_x, BUTTON_DEPTH, 0xff960099U, 0xf).special_track = track;
                switch_x = switch_x + SWITCH_SPACING;
                builder.add_text(0xff0ae6e6U, "Switch Right", no_text, switch_x, 0.0f, BUTTON_LABEL_DEPTH);
                builder.add_button(path("base:data/coaster/controlpanel/3d/A-B Button Type 1.nl2sco"), switch_x, BUTTON_DEPTH, 0xff789900U, 0x10).special_track = track;
                auto const next_x = switch_x + SWITCH_SPACING;
                auto const skipped_x = next_x + SWITCH_SPACING;
                switch_x = special_count == 2 ? skipped_x : next_x;
                ++matched;
                if (matched == SPECIAL_TRACK_LABEL_LIMIT) {
                    break;
                }
            }
            ++index;
            if (index == special_count) {
                break;
            }
        }
    }
    if (maintenance_guarded) {
        builder.add_object(path("base:data/coaster/controlpanel/3d/display/Control Panel Display.nl2sco"), 0.25f, 0.0f, -0.05f);
    } else {
        std::vector<BlockNode*> nodes;
        auto const node_count = static_cast<std::uint32_t>(coaster->block_nodes.size());
        if (static_cast<std::int32_t>(node_count) >= 1) {
            for (std::size_t index = 0; index != node_count; ++index) {
                auto* const node = checked_element(coaster->block_nodes, index);
                if (!node->has_block) {
                    continue;
                }
                if (node->next_nodes.empty() && node->prev_nodes.empty()) {
                    continue;
                }
                nodes.push_back(node);
            }
        }
        auto const grid_count = static_cast<std::uint32_t>(nodes.size());
        if (static_cast<std::int32_t>(grid_count) > 1) {
            auto const wide = grid_count > 12;
            std::uint32_t const columns = wide ? 7 : 6;
            auto const advance = wide ? 0.058333334f : 0.07f;
            std::uint64_t const index_limit = wide ? 0xd : 0xb;
            std::uint64_t const last_index = grid_count - 1;
            auto grid_x = GRID_START_X;
            auto grid_z = -0.16999999f;
            std::string device_name;
            for (std::uint64_t index = 0;; ++index) {
                auto* const node = nodes[index];
                if (node->section != nullptr) {
                    switch (node->section->settings.type) {
                    case SectionType::station:
                        device_name.assign("Station");
                        break;
                    case SectionType::lift:
                        device_name.assign("Lift");
                        break;
                    case SectionType::brake:
                        device_name.assign("Brakes");
                        break;
                    case SectionType::storage:
                        device_name.assign("Storage");
                        break;
                    default:
                        device_name.clear();
                        break;
                    }
                }
                if (index != 0 && static_cast<std::uint32_t>(index) % columns == 0) {
                    grid_x = GRID_START_X;
                    grid_z = grid_z + 0.21000001f;
                }
                builder.add_text(0xff121212U, device_name, no_text, grid_x, 0.0f, grid_z);
                auto const lamp_depth = grid_z + 0.005f;
                auto& lamp = builder.add_object(path("base:data/coaster/controlpanel/3d/A-B Lamp Type 1.nl2sco"), grid_x, LABEL_Y, lamp_depth);
                lamp.function_identifier = 1;
                lamp.block_node = node;
                if (node->supports_manual_advance_forward() != 0) {
                    builder.add_text(0xff0ae6e6U, "Forward", no_text, grid_x, 0.0f, grid_z + GRID_FORWARD_OFFSET);
                    builder.add_button(path("base:data/coaster/controlpanel/3d/A-B Button Type 1.nl2sco"), grid_x, lamp_depth + GRID_FORWARD_OFFSET, 0xffff1919U, 0xd).block_node = node;
                }
                if (node->supports_manual_advance_backward() != 0) {
                    builder.add_text(0xff0ae6e6U, "Backward", no_text, grid_x, 0.0f, grid_z + GRID_BACKWARD_OFFSET);
                    builder.add_button(path("base:data/coaster/controlpanel/3d/A-B Button Type 1.nl2sco"), grid_x, lamp_depth + GRID_BACKWARD_OFFSET, 0xffff1919U, 0xe).block_node = node;
                }
                grid_x = advance + grid_x;
                if (index == index_limit || index == last_index) {
                    break;
                }
            }
        }
    }
    builder.add_object(path("base:data/coaster/controlpanel/3d/labels/NoLimits Industries Label.nl2sco"), 0.0f, 0.0f, 0.236f);
    auto step = job_state->begin_progress_step(builder.labels.size());
    for (auto const& label : builder.labels) {
        place_label(job_state, park, label, section, coaster, intern, frame, rotation, step);
    }
}
}
