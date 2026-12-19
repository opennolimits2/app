#include "nolimits/coaster_intern.hpp"

#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/engine.hpp"
#include "engine/entity.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/game_object.hpp"
#include "engine/gui/gui_modal.hpp"
#include "engine/intern/memory_file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/job_used_in_scope.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material.hpp"
#include "engine/matrix.hpp"
#include "engine/model.hpp"
#include "engine/node.hpp"
#include "engine/prog_mesh_object.hpp"
#include "engine/render_moving_object.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scene_model.hpp"
#include "engine/scene_model_game_object.hpp"
#include "engine/shared_resource.hpp"
#include "engine/shared_resource_class.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/text_format.hpp"
#include "engine/texture_load_options.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"
#include "nolimits/brake_device.hpp"
#include "nolimits/building_group.hpp"
#include "nolimits/cache_file_manager.hpp"
#include "nolimits/beam_option.hpp"
#include "nolimits/chain_device.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/device.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_coaster_internal_entity.hpp"
#include "nolimits/final_render_dynamic_single_object.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_model_flags.hpp"
#include "nolimits/final_render_model_loading.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/final_render_shared_resource.hpp"
#include "nolimits/final_render_station_building.hpp"
#include "nolimits/final_render_station_gate_object.hpp"
#include "nolimits/final_render_static_single_object.hpp"
#include "nolimits/model_color_detail.hpp"
#include "nolimits/model_file_stamps.hpp"
#include "nolimits/model_loading_steps.hpp"
#include "nolimits/model_node_merging.hpp"
#include "nolimits/model_post_processing.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/option_names.hpp"
#include "nolimits/park.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/prog_mesh_creation_handle.hpp"
#include "nolimits/railing_light_handler_entity.hpp"
#include "nolimits/ref_object_list.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_arguments.hpp"
#include "nolimits/scoped_creation_mesh_builder.hpp"
#include "nolimits/section.hpp"
#include "nolimits/section_device_meshes.hpp"
#include "nolimits/section_devices.hpp"
#include "nolimits/segment_mesh.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_building.hpp"
#include "nolimits/station_ambience_sounds_handler_entity.hpp"
#include "nolimits/station_gate_extents.hpp"
#include "nolimits/station_gates_device.hpp"
#include "nolimits/station_layout.hpp"
#include "nolimits/station_light_handler_entity.hpp"
#include "nolimits/station_mesh_pair.hpp"
#include "nolimits/station_parameters.hpp"
#include "nolimits/station_scene_objects.hpp"
#include "nolimits/steel_catwalk.hpp"
#include "nolimits/structure_frame.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/support_footer_build.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/template_collision.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_attachment.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_end_connection.hpp"
#include "nolimits/track_end_extents.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_segment_build.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_segmentation.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_slot_modules.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_tunnel.hpp"
#include "nolimits/train.hpp"
#include "nolimits/transfer_table_special_track.hpp"
#include "nolimits/tunnel_convex_intersector.hpp"
#include "nolimits/tunnel_profile.hpp"
#include "nolimits/tunnel_render_object.hpp"
#include "nolimits/unit_system_calls.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr auto NEGATIVE_ROUNDING_DOUBLE = -0x1.ffffffffffffcp-2;
constexpr auto NEGATIVE_ROUNDING_FLOAT = -0.49999988f;
constexpr std::int32_t SPEED_BUFFER_SIZE = 0x14;

enum class SplinePickEstimate {
    speed = 0,
    g_forces = 1,
    time = 2,
};
}

CoasterIntern::SpecialSplinePickObject::SpecialSplinePickObject(NLCoaster const* coaster) : coaster(coaster) {
}

CoasterIntern::SpecialSplinePickObject::~SpecialSplinePickObject() = default;

bool CoasterIntern::SpecialSplinePickObject::describe_pick(std::int64_t kind, std::string* text, double sample) {
    auto const shown_estimate = static_cast<SplinePickEstimate>(kind);
    if (shown_estimate != SplinePickEstimate::time && shown_estimate != SplinePickEstimate::g_forces && shown_estimate != SplinePickEstimate::speed) {
        return false;
    }
    auto const index = static_cast<std::int32_t>(sample + (sample >= 0.0 ? 0.5 : NEGATIVE_ROUNDING_DOUBLE));
    if (index < 0) {
        return false;
    }
    if (static_cast<std::uint64_t>(static_cast<std::uint32_t>(index)) >= comb_points.size()) {
        return false;
    }
    auto const& estimate = comb_points[index];
    if (shown_estimate == SplinePickEstimate::g_forces) {
        auto const scaled_first = estimate.x * 100.0f;
        auto const rounded_first = static_cast<std::int32_t>(scaled_first + (scaled_first >= 0.0f ? 0.5f : NEGATIVE_ROUNDING_FLOAT));
        auto const scaled_second = estimate.y * 100.0f;
        auto const rounded_second = static_cast<std::int32_t>(scaled_second + (scaled_second >= 0.0f ? 0.5f : NEGATIVE_ROUNDING_FLOAT));
        engine::format_text(*text, "Estimated G-Forces: %g vertG ; %g latG", static_cast<double>(rounded_second) / -100.0,
                          static_cast<double>(rounded_first) / -100.0);
        return true;
    }
    if (shown_estimate == SplinePickEstimate::speed) {
        if (estimate.y < 0.0f) {
            text->assign("Estimated Speed: Imaginary");
            return true;
        }
        auto* const units = unit_system().get();
        auto const digits = static_cast<std::int32_t>(std::ceil(std::log10(units->speed_to_unit(625.0 / 9.0))));
        std::array<char, SPEED_BUFFER_SIZE> buffer;
        units->format_speed(static_cast<double>(estimate.y), digits, SPEED_BUFFER_SIZE, buffer.data());
        text->assign("Estimated Speed: ");
        text->append(buffer.data());
        return true;
    }
    if (estimate.y < 0.0f) {
        if (coaster == nullptr) {
            text->assign("Estimated Time: not visited");
            return true;
        }
        if (coaster->operating_mode == OperatingMode::scripted) {
            text->assign("Estimated Time: not available in scripted mode");
            return true;
        }
        if (coaster->operating_mode == OperatingMode::maintenance_guarded) {
            text->assign("Estimated Time: not available in shuttle mode");
            return true;
        }
        text->assign("Estimated Time: not visited");
        return true;
    }
    auto const time = static_cast<double>(estimate.y);
    auto const scaled = time * 100.0;
    auto const rounded = static_cast<std::int32_t>(scaled + (scaled >= 0.0 ? 0.5 : NEGATIVE_ROUNDING_DOUBLE));
    auto const rounded_time = static_cast<double>(rounded) / 100.0;
    auto const minutes = static_cast<std::int32_t>(std::floor(time / 60.0));
    auto const seconds = static_cast<std::int32_t>(std::floor(std::fmod(time, 60.0)));
    auto const hundredths = static_cast<std::int32_t>(std::floor(std::fmod(scaled, 100.0)));
    engine::format_text(*text, "Estimated Time: %.2f sec (%.2d:%.2d%c%.2d)", rounded_time, minutes, seconds, engine::locale_decimal_point(), hundredths);
    if (hint_timestamp_reset) {
        hint_timestamp_reset = false;
        hint_timestamp = static_cast<std::uint32_t>(engine::System::milliseconds());
    }
    auto const elapsed = static_cast<std::uint32_t>(engine::System::milliseconds()) - hint_timestamp;
    if ((elapsed >> 4) <= 0x270) {
        text->append("     Hint: Time can be reset using Track Trigger.");
    }
    return true;
}

CoasterIntern::CoasterIntern(NLCoaster* coaster) : owner_coaster(coaster) {
}

CoasterIntern::~CoasterIntern() {
    {
        engine::JobState job_state;
        clear(&job_state);
    }
}

void CoasterIntern::clear(engine::JobState* job_state) {
    if (owner_coaster != nullptr) {
        auto* const park = owner_coaster->park;
        auto const track_count = static_cast<std::uint32_t>(owner_coaster->tracks.size());
        if (static_cast<std::int32_t>(track_count) >= 1) {
            for (std::uint64_t index = 0; index != track_count; ++index) {
                auto const& tracks = owner_coaster->tracks;
                ASSERT_VECTOR_INDEX(index, tracks.size());
                tracks[index].detach_all_sections();
            }
        }
        auto const special_track_count = static_cast<std::uint32_t>(owner_coaster->special_tracks.size());
        if (static_cast<std::int32_t>(special_track_count) >= 1) {
            for (std::uint64_t index = 0; index != special_track_count; ++index) {
                auto const& special_tracks = owner_coaster->special_tracks;
                ASSERT_VECTOR_INDEX(index, special_tracks.size());
                special_tracks[index]->release_hosted_objects();
            }
        }
        auto const train_count = static_cast<std::uint32_t>(owner_coaster->trains.size());
        if (static_cast<std::int32_t>(train_count) >= 1) {
            for (std::uint64_t index = 0; index != train_count; ++index) {
                auto const& trains = owner_coaster->trains;
                ASSERT_VECTOR_INDEX(index, trains.size());
                trains[index]->release_sounds_and_scene_objects();
            }
        }
        if (park != nullptr) {
            for (auto const& instance : scene_object_instances) {
                park->remove_coaster_scene_object_instance(instance.get());
            }
        }
    }
    detach_terrain(job_state);
    shared_objects.clear();
    scene_object_instances.clear();
    while (retained_chain != nullptr) {
        auto next = std::move(retained_chain->next_linked_list);
        retained_chain->owner_intern = nullptr;
        retained_chain = std::move(next);
    }
    for (auto const& entity : render_entities) {
        static_cast<engine::GameObject*>(entity.get())->remove_from_octree();
    }
    render_entities.clear();
    bounded_elements.elements.clear();
    control_panel_frames.clear();
}

namespace {
constexpr std::uint64_t LOAD_STEP_COUNT = 2;

constexpr std::uint64_t INSTANCE_STEP_COUNT = 0x64;

constexpr std::int32_t catwalk_light_load_mode = 3;

constexpr std::uint32_t catwalk_light_render_flags = 0x10000;

std::shared_ptr<NLSceneObject> load_catwalk_light_scene_object(Park& park, engine::JobState& job, CoasterStyleSettings const* settings) {
    engine::FilePath const path("base:data/coaster/lights/catwalk_light.nl2sco");
    std::int32_t load_result = 0;
    return park.load_scene_object(job, path, catwalk_light_load_mode, settings, &load_result);
}
}

void CoasterIntern::build_catwalk_strut_object(engine::JobState* job, engine::Vector3<float> const* offset, engine::Matrix4x3rm<float> const* frame,
                                                 bool flipped, CoasterStyleSettings* settings, Track const* track, std::uint32_t color) {
    auto load_step = job->begin_progress_step(LOAD_STEP_COUNT);
    load_step.set(1, nullptr);
    auto* const park = owner_coaster->park;
    auto scene_object = load_catwalk_light_scene_object(*park, *job, settings);
    load_step.set(1, nullptr);
    if (scene_object == nullptr) {
        return;
    }
    auto instance_step = job->begin_progress_step(INSTANCE_STEP_COUNT);
    instance_step.set(0x63, nullptr);
    SceneObjectInstanceArguments arguments;
    arguments.position = *offset;
    auto reference = scene_object.get()->create_instance(job, &arguments);
    instance_step.set(1, nullptr);
    auto* const scene_instance = reference.get();
    if (scene_instance == nullptr) {
        return;
    }
    scene_instance->set_render_flags(&catwalk_light_render_flags);
    scene_instance->set_lights_color(0.12f, color);
    add_scene_object_instance(scene_instance);
    engine::IntrusivePointer<RailingLightHandlerEntity> const handler(
        new RailingLightHandlerEntity(this, job, scene_instance, track, frame, offset, flipped));
    link_entity(handler.get());
    scene_instance->update_transform(job);
}

void CoasterIntern::link_entity(FinalRenderCoasterInternalEntity* entity) {
    if (entity == nullptr) {
        return;
    }
    ASSERT(entity->next_linked_list == nullptr);
    entity->next_linked_list = std::move(retained_chain);
    retained_chain = engine::IntrusivePointer<FinalRenderCoasterInternalEntity>::retained(entity);
}

void CoasterIntern::add_scene_object_instance(SceneObjectInstance* instance) {
    owner_coaster->park->add_coaster_scene_object_instance(instance);
    scene_object_instances.push_back(engine::IntrusivePointer<SceneObjectInstance>::retained(instance));
}

void CoasterIntern::add_control_panel_frame(engine::Matrix4x3rm<float> const* frame) {
    control_panel_frames.emplace_back(*frame);
}

std::uint64_t CoasterIntern::signed_total(std::int32_t count) {
    return static_cast<std::uint64_t>(static_cast<std::int64_t>(count));
}

void CoasterIntern::rebuild(engine::JobState* job_state) {
    PathTable table;
    auto step = job_state->begin_progress_step(5);
    step.set(1, "Creating Tunnels");
    ASSERT(owner_coaster != nullptr);
    build_tunnels(job_state, &table);
    step.set(1, "Creating Tracks");
    build_track_meshes(job_state, &table);
    step.set(1, "Creating Trains");
    build_trains(job_state, &table);
    step.set(1, "Creating Buildings");
    build_buildings(job_state, &table);
    step.set(1, "Creating Supports");
    auto* const coaster = owner_coaster;
    if (coaster->supports == nullptr) {
        return;
    }
    coaster->supports->build(render_entities, job_state, &table, &coaster->style_settings, coaster);
}

void CoasterIntern::build_tunnels(engine::JobState* job_state, PathTable* table) {
    auto* const coaster = owner_coaster;
    auto const track_count = static_cast<std::uint64_t>(coaster->tracks.size());
    if (static_cast<std::int32_t>(track_count) >= 1) {
        std::uint32_t tunnel_index = 0;
        for (std::uint64_t track_position = 0; track_position != static_cast<std::uint32_t>(track_count); ++track_position) {
            auto const& tracks = coaster->tracks;
            ASSERT_VECTOR_INDEX(track_position, tracks.size());
            auto* const track = tracks.data() +track_position;
            auto& segments = track->segmentation()->segments;
            auto const segment_count = static_cast<std::uint64_t>(segments.size());
            if (static_cast<std::int32_t>(segment_count) < 1) {
                continue;
            }
            for (std::uint64_t segment_position = 0; segment_position != static_cast<std::uint32_t>(segment_count); ++segment_position) {
                if (segments[segment_position]->settings.tunnel == TunnelType::none) {
                    continue;
                }
                build_track_tunnel(job_state, table, track, segment_position, tunnel_index);
                ++tunnel_index;
            }
        }
    }
    attach_terrain(job_state);
}

bool CoasterIntern::detach_terrain(engine::JobState* job_state) {
    auto* const park = owner_coaster != nullptr ? owner_coaster->park : nullptr;
    auto* const terrain = park != nullptr ? park->terrain.get() : nullptr;
    auto changed = false;
    if (terrain != nullptr) {
        auto const tile_count = static_cast<std::int32_t>(terrain->tiles.size());
        for (auto const index : carved_tile_indices) {
            if (index >= 0 && index < tile_count) {
                changed |= terrain->tiles[static_cast<std::size_t>(index)]->detach_tunnels(*job_state, bounded_elements);
            }
        }
        for (auto const index : water_cutout_tile_indices) {
            if (index >= 0 && index < tile_count) {
                terrain->tiles[static_cast<std::size_t>(index)]->remove_water_cutouts(static_cast<std::int32_t>(owner_coaster->entity_id));
            }
        }
    }
    auto const attached = !carved_tile_indices.empty() || !water_cutout_tile_indices.empty();
    carved_tile_indices.clear();
    water_cutout_tile_indices.clear();
    if (changed) {
        terrain->apply_changes(*job_state, 0);
    }
    return attached;
}

void CoasterIntern::attach_terrain(engine::JobState* job_state) {
    if (bounded_elements.empty() || owner_coaster == nullptr || owner_coaster->park == nullptr) {
        return;
    }
    auto* const terrain = owner_coaster->park->terrain.get();
    if (terrain == nullptr) {
        return;
    }
    auto const tile_count = static_cast<std::int32_t>(terrain->tiles.size());
    auto changed = false;
    for (std::int32_t index = 0; index < tile_count; ++index) {
        auto* const tile = terrain->tiles[static_cast<std::size_t>(index)].get();
        auto const attachment = tile->attach_tunnels(*job_state, bounded_elements);
        if (attachment != TunnelAttachment::untouched) {
            carved_tile_indices.push_back(index);
            changed |= attachment == TunnelAttachment::carved;
        }
        if (tile->apply_water_cutouts(*job_state, &bounded_elements, static_cast<std::int32_t>(owner_coaster->entity_id))) {
            water_cutout_tile_indices.push_back(index);
        }
    }
    if (changed) {
        terrain->apply_changes(*job_state, 0);
    }
}

void CoasterIntern::build_trains(engine::JobState* job_state, PathTable* table) {
    auto* const coaster = owner_coaster;
    auto const train_count = static_cast<std::uint32_t>(coaster->trains.size());
    if (static_cast<std::int32_t>(train_count) >= 1) {
        for (std::uint64_t index = 0; index != train_count; ++index) {
            auto step = job_state->begin_progress_step(signed_total(train_count));
            step.set(1, nullptr);
            auto const& trains = coaster->trains;
            ASSERT_VECTOR_INDEX(index, trains.size());
            auto* const train = trains[index].get();
            if (train->on_track) {
                build_train(job_state, table, static_cast<std::int32_t>(index), train);
            }
        }
    }
    coaster->update_train_rendered_objects();
}

void CoasterIntern::build_buildings(engine::JobState* job_state, PathTable* table) {
    auto* const coaster = owner_coaster;
    std::vector<StationPair> station_pairs;
    std::vector<BuildingGroup> groups;
    std::vector<Segment*> section_segments;
    coaster->collect_building_storage_sections(&station_pairs);
    coaster->collect_building_groups(&groups);
    auto outer_step = job_state->begin_progress_step(2);
    outer_step.set(1, nullptr);
    {
        auto const group_count = static_cast<std::uint32_t>(groups.size());
        auto groups_step = job_state->begin_progress_step(signed_total(group_count));
        if (static_cast<std::int32_t>(group_count) >= 1) {
            for (std::uint64_t index = 0; index != group_count; ++index) {
                groups_step.set(1, nullptr);
                build_building_group(job_state, table, groups.data() + index);
            }
        }
    }
    outer_step.set(1, nullptr);
    auto const track_count = static_cast<std::uint32_t>(coaster->tracks.size());
    auto tracks_step = job_state->begin_progress_step(signed_total(track_count));
    if (static_cast<std::int32_t>(track_count) < 1) {
        return;
    }
    for (std::uint64_t track_position = 0; track_position != track_count; ++track_position) {
        tracks_step.set(1, nullptr);
        auto const& tracks = coaster->tracks;
        ASSERT_VECTOR_INDEX(track_position, tracks.size());
        auto* const track = tracks.data() +track_position;
        auto* const segmentation = track->segmentation();
        auto sections_step = job_state->begin_progress_step(2);
        sections_step.set(1, nullptr);
        auto const section_count = static_cast<std::uint32_t>(segmentation->sections.size());
        {
            auto section_loop_step = job_state->begin_progress_step(signed_total(section_count));
            if (static_cast<std::int32_t>(section_count) >= 1) {
                for (std::uint64_t section_position = 0; section_position != section_count; ++section_position) {
                    section_loop_step.set(1, nullptr);
                    auto* const section = segmentation->sections[section_position];
                    segmentation->collect_section_segments(section, section_segments);
                    ASSERT(!section_segments.empty());
                    build_section_buildings(job_state, table, section, section_segments.front(), &station_pairs);
                }
            }
        }
        sections_step.set(1, nullptr);
        auto const* const special_track = track->special_track();
        if (special_track != nullptr) {
            build_special_track_buildings(job_state, table, special_track);
        }
    }
}

void CoasterIntern::build_track_meshes(engine::JobState* job_state, PathTable* table) {
    if (owner_coaster == nullptr) {
        return;
    }
    auto outer_step = job_state->begin_progress_step(100);
    outer_step.set(95, nullptr);
    std::vector<TrackAttachmentRecord> attachment_records;
    owner_coaster->collect_track_attachment_records(attachment_records);
    {
        auto const track_count = static_cast<std::uint32_t>(owner_coaster->tracks.size());
        auto tracks_step = job_state->begin_progress_step(signed_total(track_count));
        if (static_cast<std::int32_t>(track_count) >= 1) {
            for (std::uint64_t index = 0; index != track_count; ++index) {
                tracks_step.set(1, nullptr);
                auto const& tracks = owner_coaster->tracks;
                ASSERT_VECTOR_INDEX(index, tracks.size());
                build_track_section_meshes(job_state, table, tracks.data() +index, &attachment_records);
            }
        }
    }
    outer_step.set(5, nullptr);
    auto const special_track_count = static_cast<std::uint32_t>(owner_coaster->special_tracks.size());
    auto special_step = job_state->begin_progress_step(signed_total(special_track_count));
    if (static_cast<std::int32_t>(special_track_count) >= 1) {
        for (std::uint64_t index = 0; index != special_track_count; ++index) {
            special_step.set(1, nullptr);
            auto const& special_tracks = owner_coaster->special_tracks;
            ASSERT_VECTOR_INDEX(index, special_tracks.size());
            special_tracks[index]->build_branch_objects(job_state, table, this);
        }
    }
}

namespace {
constexpr std::int32_t empty_control_panel_variant = 1;

constexpr std::int32_t tabletop_control_panel_variant = 2;

constexpr std::int32_t other_control_panel_variant = 3;

StationPair* find_station_pair(std::vector<StationPair>* pairs, NLSection* section) {
    for (auto* pair = pairs->data(); pair != pairs->data() + pairs->size(); ++pair) {
        if (pair->first == section || pair->second == section) {
            return pair;
        }
    }
    return nullptr;
}

std::int32_t control_panel_variant(NLSceneObject const* scene_object) {
    engine::FilePath const desk("intern:data/coaster/controlpanel/3d/panels/Empty Control Panel Desk.nl2sco");
    if (desk.text == scene_object->path.text) {
        return empty_control_panel_variant;
    }
    engine::FilePath const tabletop("intern:data/coaster/controlpanel/3d/panels/Empty Control Panel Tabletop.nl2sco");
    return tabletop.text == scene_object->path.text ? tabletop_control_panel_variant : other_control_panel_variant;
}
}

void CoasterIntern::build_scene_object_control_panel(engine::JobState* job_state, NLSection* section) {
    auto* const coaster = owner_coaster;
    std::string name = section->settings.control_panel_object_name();
    engine::trim(name);
    auto const* const section_name = section->settings.name().c_str();
    auto const* const coaster_name = coaster->name().c_str();
    if (name.empty()) {
        engine::add_job_warning_formatted(*job_state, "Station Control Panel Generator: Scene object instance name is empty for coaster '%s' at station '%s'\n", coaster_name, section_name);
        return;
    }
    auto* const park = coaster->park;
    if (park == nullptr) {
        return;
    }
    SceneObjectInstance* found = nullptr;
    for (auto const& entry : park->scene_object_instances) {
        auto* const candidate = entry.get();
        if (instance_name(candidate) != name) {
            continue;
        }
        if (found != nullptr) {
            engine::add_job_warning_formatted(*job_state, "Station Control Panel Generator: Multiple scene object instances with name %s detected\n", name.c_str());
            return;
        }
        found = candidate;
    }
    if (found == nullptr) {
        engine::add_job_warning_formatted(*job_state, "Station Control Panel Generator: No scene object instance found with name %s for coaster '%s' at station '%s'\n", name.c_str(), coaster_name, section_name);
        return;
    }
    engine::Matrix4x3rm<float> frame = {{{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}}}};
    engine::Vector3<float> const scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    compose_instance_frame(&found->rotation, &found->translation, &scale, &frame);
    build_station_control_panel(job_state, section, coaster, this, &frame, control_panel_variant(found->scene_object.get()));
}

void CoasterIntern::append_entity(engine::IntrusivePointer<engine::Entity> entity) {
    if (entity.get() == nullptr) {
        return;
    }
    append_render_entity(entity.get());
}

void CoasterIntern::build_building_group(engine::JobState* job_state, PathTable* table, BuildingGroup* group) {
    if (group->sections.empty()) {
        return;
    }
    auto* const coaster = owner_coaster;
    auto* const first_section = group->sections.front();
    CoasterStyleSettings settings = coaster->style_settings;
    std::vector<Segment*> segments;
    first_section->track()->segmentation()->collect_section_segments(first_section, segments);
    ASSERT(!segments.empty());
    segments.front()->settings.apply_overrides(&settings);
    append_entity(build_storage_building_entity(job_state, this, table, &settings, group));
}

void CoasterIntern::build_section_buildings(engine::JobState* job_state, PathTable* table, NLSection* section, Segment* first_segment,
                                              std::vector<StationPair>* station_pairs) {
    if (section->settings.type != SectionType::station) {
        return;
    }
    auto* const pair = find_station_pair(station_pairs, section);
    auto* const coaster = owner_coaster;
    CoasterStyleSettings settings = coaster->style_settings;
    first_segment->settings.apply_overrides(&settings);
    auto* const style = coaster->style.get();
    auto const gates_required = !style->station.no_gates;
    auto const station_option = section->settings.station_display;
    auto roof_required = false;
    auto gates_phase = false;
    if (station_option == StationBuildingOption::full_building || station_option == StationBuildingOption::no_roof) {
        roof_required = station_option == StationBuildingOption::full_building;
        append_entity(build_station_floor_entity(job_state, this, table, &settings, section, pair));
        gates_phase = gates_required;
    } else if (station_option == StationBuildingOption::with_gates) {
        gates_phase = gates_required;
    }
    if (gates_phase && section->settings.gates_disabled == 0) {
        auto* const gates = section->gates.get();
        if (gates != nullptr) {
            if (style->station.double_sided_entrance || !section->settings.right_entrance) {
                build_station_gate_meshes(job_state, table, &settings, section, pair, gates, false);
            }
            if (style->station.double_sided_entrance || section->settings.right_entrance) {
                build_station_gate_meshes(job_state, table, &settings, section, pair, gates, true);
            }
        }
    }
    if (roof_required && (pair == nullptr || pair->first == section)) {
        append_entity(build_station_roof_entity(job_state, this, table, &settings, section, pair));
    }
    if (section->settings.control_panel == StationControlPanelOption::at_scene_object_location) {
        build_scene_object_control_panel(job_state, section);
    }
}

namespace {
constexpr std::uint32_t event_pump_interval = 1000;

constexpr engine::ShaderFlag prog_mesh_shader_flags{};

constexpr auto prog_mesh_object_flags = engine::GameObjectFlag::visible_children;

struct PayloadScope {
    engine::SharedResourceKey payload;
};
}

void CoasterIntern::wait_for_prog_mesh_creation(ProgMeshCreationHandle* handle) {
    auto start = engine::System::milliseconds();
    if (!handle->advance()) {
        return;
    }
    std::int32_t steps = 0;
    while (true) {
        if (steps < 100) {
            ++steps;
            if (!handle->advance()) {
                return;
            }
            continue;
        }
        auto const now = engine::System::milliseconds();
        if (static_cast<std::uint32_t>(now) - static_cast<std::uint32_t>(start) > event_pump_interval) {
            engine::renderer_pump_messages();
            start = now;
        }
        steps = 0;
        if (!handle->advance()) {
            return;
        }
    }
}

void CoasterIntern::load_nlpm_prog_mesh(engine::JobState* job_state, PathTable* table, engine::FilePath const* path, engine::SharedResourceKey const* key,
                                          CoasterStyleSettings* settings, ModuleEntry* options, FinalRenderModelFlags const* flags,
                                          engine::IntrusivePointer<engine::ProgMeshObject>& prog_mesh) {
    auto file = engine::open_file(*path);
    if (file.get() == nullptr) {
        return;
    }
    prog_mesh = load_final_render_prog_mesh(job_state, file.get(), key, table, settings, &prog_mesh_shader_flags, &prog_mesh_object_flags, options,
                                            flags);
}

void CoasterIntern::load_nlpmx_prog_mesh(engine::JobState* job_state, PathTable* table, engine::FilePath const* path, engine::SharedResourceKey const* key,
                                           CoasterStyleSettings* settings, ModuleEntry* options, FinalRenderModelFlags const* flags,
                                           engine::IntrusivePointer<engine::ProgMeshObject>& prog_mesh) {
    engine::FilePath resolved = *path;
    resolved.remove_extension();
    resolve_model_file_path(&resolved, false);
    if (resolved.text.empty()) {
        return;
    }
    ModelFileStamps stamps = {};
    engine::FilePath cache_path = resolved;
    cache_path.remove_extension();
    cache_path.append(NLPM_EXTENSION);
    auto* const manager = cache_file_manager.get();
    engine::IntrusivePointer<engine::File> file;
    if (manager != nullptr && stamps.compute(&resolved, path)) {
        file = manager->read_cached_file(&cache_path, true, MODEL_CACHE_HEADER_SIZE, &stamps);
    }
    if (file.get() == nullptr) {
        ProgMeshCreationHandle handle(false);
        auto const identity = engine::Matrix4x3rm<float>::identity();
        if (!handle.begin(job_state, &resolved, MeshVariantOption::car, options->static_object, &identity)) {
            return;
        }
        wait_for_prog_mesh_creation(&handle);
        if (!handle.prepare_levels(job_state, path)) {
            return;
        }
        file = engine::intern::create_memory_file(cache_path, 0, nullptr, false);
        if (!handle.write(job_state, file.get())) {
            return;
        }
        auto* const writer = cache_file_manager.get();
        if (writer != nullptr) {
            writer->write_cached_file(file.get(), &cache_path, MODEL_CACHE_HEADER_SIZE, &stamps);
        }
    }
    prog_mesh = load_final_render_prog_mesh(job_state, file.get(), key, table, settings, &prog_mesh_shader_flags, &prog_mesh_object_flags, options,
                                            flags);
}

engine::IntrusivePointer<engine::RefObject> CoasterIntern::build_model_render_object(engine::JobState* job_state, PathTable* table, engine::FilePath const* path,
                                                                                  CoasterStyleSettings const* settings, ModuleEntry* options,
                                                                                  FinalRenderModelFlags const* flags) {
    engine::IntrusivePointer<engine::RefObject> result;
    engine::IntrusivePointer<engine::Model> model_reference;
    engine::IntrusivePointer<engine::RefObject> moving;
    engine::IntrusivePointer<engine::ProgMeshObject> prog_mesh;
    std::shared_ptr<FinalRenderSharedResource> resource;
    engine::ScopedSharedResourceKey scoped_key;
    PayloadScope payload_scope;
    std::string extension;
    CoasterStyleSettings settings_copy = *settings;
    options->apply_color(&settings_copy);
    settings_copy.serialize(payload_scope.payload, true);
    options->serialize(payload_scope.payload);
    auto const payload_size = payload_scope.payload.bytes.size();
    if (!engine::build_resource_key(*job_state, scoped_key.key, final_render_model_resource_class().name.data(), payload_size, payload_scope.payload.bytes.data(), *path)) {
        return result;
    }
    resource = engine::get_shared_resource_as<FinalRenderSharedResource>(scoped_key.key);
    if (resource.get() != nullptr) {
        auto* const object = resource->object.get();
        if (object == nullptr) {
            return result;
        }
        auto* const moving_candidate = dynamic_cast<engine::RenderMovingObject*>(object);
        if (moving_candidate != nullptr) {
            moving = engine::IntrusivePointer<engine::RefObject>::retained(static_cast<engine::RefObject*>(moving_candidate));
            result = moving_candidate->clone();
        } else {
            auto* const prog_mesh_candidate = dynamic_cast<engine::ProgMeshObject*>(object);
            if (prog_mesh_candidate == nullptr) {
                return result;
            }
            prog_mesh = engine::IntrusivePointer<engine::ProgMeshObject>::retained(prog_mesh_candidate);
        }
    } else {
        path->get_extension(extension);
        engine::to_lower(extension);
        if (extension == NLPM_EXTENSION) {
            load_nlpm_prog_mesh(job_state, table, path, &scoped_key.key, &settings_copy, options, flags, prog_mesh);
        } else if (extension == NLPMX_EXTENSION) {
            load_nlpmx_prog_mesh(job_state, table, path, &scoped_key.key, &settings_copy, options, flags, prog_mesh);
        } else {
            engine::FilePath directory;
            path->get_directory(directory);
            engine::SceneLoadOptions load_options;
            load_options.first = true;
            load_options.y_up = true;
            load_options.head_nodes_to_cameras = true;
            load_options.target_nodes_to_look_at = true;
            load_options.lightwave_scene_option = options->replacements.empty();
            model_reference = engine::load_scene_model(*job_state, *path, directory, &load_options);
            if (model_reference.get() != nullptr) {
                {
                    engine::JobUsedInScope const used_in_scope(*job_state, *path);
                    auto* const model = model_reference.get();
                    apply_module_entry_nodes(model, options);
                    replace_model_materials_from_directory(job_state, table, &directory, model, true);
                    remove_degenerate_meshes(model, path);
                    flatten_model_nodes(model);
                    apply_box_texture_mapping(model, {});
                    assign_wheel_detail_ranges(model);
                    optimize_model_meshes(model, path);
                    FinalRenderModelFlags model_flags = *flags;
                    model_flags.train_model = true;
                    if (options->new_specular) {
                        model_flags.new_specular = true;
                    }
                    create_final_render_objects_from_model(job_state, table,
                                                           model, &settings_copy, &model_flags, nullptr);
                    build_wheel_spin_keys(model, path);
                    engine::ShaderFlag const shader_flags{};
                    auto const object_flags = engine::GameObjectFlag::visible_children;
                    auto* const instance = new engine::RenderMovingObject(*job_state, &shader_flags, &object_flags, model);
                    moving.reset(static_cast<engine::RefObject*>(instance));
                    model_reference.reset();
                    resource = std::make_shared<FinalRenderSharedResource>(static_cast<engine::RefObject*>(instance));
                    engine::register_shared_resource(scoped_key.key, resource);
                    shared_objects.push_back(resource);
                }
                result = static_cast<engine::RenderMovingObject*>(moving.get())->clone();
            }
        }
    }
    if (prog_mesh.get() != nullptr) {
        auto created = prog_mesh->create_node_object();
        result = created;
    }
    if (result.get() != nullptr) {
        static_cast<engine::GameObject*>(result.get())->set_render_layers(0x20000);
    }
    return result;
}

void CoasterIntern::build_device_part_mesh(engine::JobState* job_state, PathTable* table, Track const* track, Device* device, engine::FilePath* path,
                                             engine::Matrix4x3rm<float>* frame, CoasterStyleSettings* settings, float scale, bool in_tunnel,
                                             std::int32_t cache_variant, ModuleEntry* options) {
    auto const* const coaster = track->coaster();
    auto* const park = coaster != nullptr ? coaster->park : nullptr;
    engine::pump_job_progress(job_state, false);
    std::vector<engine::IntrusivePointer<engine::GameObject>> extra_objects;
    auto entity = build_device_part_entity(job_state, table, park, path, frame, settings, in_tunnel, scale, cache_variant,
                                           options, &extra_objects);
    if (entity.get() != nullptr) {
        track->host_object(static_cast<engine::GameObject*>(entity.get()));
        if (device != nullptr) {
            device->add_scene_object(static_cast<engine::GameObject*>(entity.get()));
        }
    }
    for (auto const& object : extra_objects) {
        if (object != nullptr) {
            track->host_object(object.get());
        }
    }
}

namespace {
WearType coaster_wear_type(NLCoaster& coaster) {
    return coaster.style_settings.wear_type;
}
}

void CoasterIntern::append_render_entity(engine::Entity* entity) {
    render_entities.push_back(engine::IntrusivePointer<engine::Entity>::retained(entity));
    static_cast<engine::GameObject*>(entity)->add_to_octree();
}

void CoasterIntern::build_chain_mesh(engine::JobState* job_state, PathTable* table, Track const* track, NLSection const* section, ChainDevice* chain) {
    auto* const coaster = owner_coaster;
    auto const wear_type = coaster_wear_type(*coaster);
    auto* const track_style = coaster->style->track_style.get();
    auto entity = build_chain_entity(job_state, table, coaster, track, section, chain, wear_type, &track_style->chain);
    if (entity.get() != nullptr) {
        append_render_entity(entity.get());
    }
    chain->set_render_chain(entity.get());
}

void CoasterIntern::build_antiroll_meshes(engine::JobState* job_state, PathTable* table, Track const* track, NLSection const* section) {
    std::vector<Segment*> segments;
    track->segmentation()->collect_section_segments(section, segments);
    auto const track_length = track->trace_length(TrackTrace::center);
    CoasterStyleSettings segment_style_settings;
    if (segments.empty()) {
        return;
    }
    auto* const coaster = owner_coaster;
    auto const* const chain_parameters = &coaster->style->track_style->chain;
    for (auto* const segment : segments) {
        auto const length = segment->length(TrackTrace::center);
        auto const start_distance = segment->start_distance(TrackTrace::center);
        auto const end_distance = segment->end_distance(TrackTrace::center);
        segment_style_settings.assign(coaster->style_settings);
        segment->settings.apply_overrides(&segment_style_settings);
        auto const overridden = segment->settings.has_tunnel();
        auto const count = segment_count(SegmentRounding::nearest, length, 8.0);
        for (std::int32_t index = 0; index < count;) {
            auto const from_distance = segment_boundary_position(index, count, track_length, length, start_distance, end_distance);
            ++index;
            auto const to_distance = segment_boundary_position(index, count, track_length, length, start_distance, end_distance);
            auto entity = build_antiroll_entity(job_state, table, coaster, track, section, &segment_style_settings, overridden, chain_parameters,
                                                from_distance, to_distance);
            if (entity.get() != nullptr) {
                append_render_entity(entity.get());
            }
        }
    }
}

void CoasterIntern::build_base_plate_meshes(engine::JobState* job_state, PathTable* table, Track const* track, NLSection const* section) {
    auto* const coaster = owner_coaster;
    auto* const track_style = coaster->style->track_style.get();
    if (!track_style->chain.has_base_plate) {
        return;
    }
    std::vector<Segment*> segments;
    track->segmentation()->collect_section_segments(section, segments);
    auto const track_length = track->trace_length(TrackTrace::center);
    CoasterStyleSettings segment_style_settings;
    if (segments.empty()) {
        return;
    }
    auto const* const chain_parameters = &track_style->chain;
    for (auto* const segment : segments) {
        auto const length = segment->length(TrackTrace::center);
        auto const start_distance = segment->start_distance(TrackTrace::center);
        auto const end_distance = segment->end_distance(TrackTrace::center);
        segment_style_settings.assign(coaster->style_settings);
        segment->settings.apply_overrides(&segment_style_settings);
        auto const overridden = segment->settings.has_tunnel();
        auto const count = segment_count(SegmentRounding::nearest, length, 14.0);
        for (std::int32_t index = 0; index < count;) {
            auto const from_distance = segment_boundary_position(index, count, track_length, length, start_distance, end_distance);
            ++index;
            auto const to_distance = segment_boundary_position(index, count, track_length, length, start_distance, end_distance);
            auto entity = build_base_plate_entity(job_state, table, coaster, track, &segment_style_settings, overridden, chain_parameters,
                                                  from_distance, to_distance);
            if (entity.get() != nullptr) {
                append_render_entity(entity.get());
            }
        }
    }
}

void CoasterIntern::build_section_segment_meshes(engine::JobState* job_state, PathTable* table, Track const* track, NLSection const* section,
                                                   TrackAttachmentCollection const* collection) {
    if (section->settings.type == SectionType::station) {
        return;
    }
    auto* const coaster = owner_coaster;
    ASSERT(coaster != nullptr);
    auto const* const owning_special_track = track->special_track();
    if (owning_special_track != nullptr && owning_special_track->swing_catwalk_switch() != nullptr) {
        return;
    }
    std::vector<Segment*> segments;
    auto const* const segmentation = track->segmentation();
    segmentation->collect_section_segments(section, segments);
    auto const* const previous_section = segmentation->previous_section(section);
    auto const* const next_section = segmentation->next_section(section);
    auto start_trim = 0.0;
    if (previous_section != nullptr && previous_section != section) {
        start_trim = previous_section->settings.type == SectionType::station ? 0.01 : 0.0;
    } else if (track->custom_track() != nullptr) {
        auto const* const connected = track->previous_end_connection().special_track;
        auto const* const switch_track = connected != nullptr ? connected->swing_catwalk_switch() : nullptr;
        if (switch_track != nullptr && switch_track->as_fork_special_track() != nullptr) {
            start_trim = 3.0;
        }
    }
    auto end_trim = 0.0;
    if (next_section != nullptr && next_section != section) {
        end_trim = next_section->settings.type == SectionType::station ? 0.01 : 0.0;
    } else if (track->custom_track() != nullptr) {
        auto const* const connected = track->next_end_connection().special_track;
        auto const* const switch_track = connected != nullptr ? connected->swing_catwalk_switch() : nullptr;
        if (switch_track != nullptr && switch_track->as_merge_special_track() != nullptr) {
            end_trim = 3.0;
        }
    }
    CoasterStyleSettings segment_style_settings;
    auto const section_type = section->settings.type;
    auto* const style = coaster->style.get();
    auto const segment_total = segments.size();
    auto step = job_state->begin_progress_step(segment_total);
    if (segments.empty()) {
        return;
    }
    auto const* const catwalk = section_type == SectionType::lift ? &style->lift_catwalk : &style->other_catwalk;
    for (std::size_t index = 0; index != segment_total; ++index) {
        step.set(1, nullptr);
        auto* const segment = segments[index];
        if (!(segment->settings.left_catwalk || segment->settings.right_catwalk) || segment->settings.has_tunnel()) {
            continue;
        }
        auto length = segment->length(TrackTrace::center);
        auto start_distance = segment->start_distance(TrackTrace::center);
        auto end_distance = segment->end_distance(TrackTrace::center);
        auto const track_length = track->trace_length(TrackTrace::center);
        auto const segment_start_trim = index == 0 ? start_trim : 0.0;
        auto const segment_end_trim = index + 1 == segment_total ? end_trim : 0.0;
        if (segment_start_trim > 0.0) {
            start_distance = advance_track_position(track->is_closed_circuit(), false, track_length, start_distance, segment_start_trim);
            length -= segment_start_trim;
        }
        if (segment_end_trim > 0.0) {
            end_distance = advance_track_position(track->is_closed_circuit(), false, track_length, end_distance, -segment_end_trim);
            length -= segment_end_trim;
        }
        if (!(length > 0.01)) {
            continue;
        }
        segment_style_settings.assign(coaster->style_settings);
        segment->settings.apply_overrides(&segment_style_settings);
        auto const options = segment->settings.mesh_options();
        auto const rail_lights_colors = segment->settings.rail_lights_colors;
        build_segment_mesh(job_state, this, table, track, &options, catwalk, &segment_style_settings, segment, length, start_distance, end_distance,
                           &rail_lights_colors, collection);
    }
}

void CoasterIntern::mirror_model_along_x(engine::Model* model) {
    auto const mesh_count = static_cast<std::int32_t>(model->mesh_count());
    if (mesh_count < 1) {
        return;
    }
    auto changed = false;
    for (std::int32_t mesh_index = 0; mesh_index != mesh_count; ++mesh_index) {
        auto* const mesh = model->mesh_at(mesh_index);
        auto* const standard_mesh = mesh->as_standard_mesh();
        if (standard_mesh == nullptr) {
            continue;
        }
        auto const vertex_count = standard_mesh->get_vertex_count();
        if (vertex_count >= 1) {
            auto& vertices = standard_mesh->vertices;
            for (std::int32_t vertex = 0; vertex != vertex_count; ++vertex) {
                vertices[vertex].position.x = -vertices[vertex].position.x;
                vertices[vertex].normal.x = -vertices[vertex].normal.x;
            }
        }
        auto* const container = standard_mesh->node_container();
        auto const entry_count = container->face_count();
        if (entry_count >= 1) {
            for (std::int32_t entry_index = 0; entry_index != entry_count; ++entry_index) {
                auto* const current_container = standard_mesh->node_container();
                auto* const entry = current_container->face(entry_index);
                std::swap(entry->vertices[0], entry->vertices[1]);
            }
        }
        standard_mesh->invalidate(engine::MeshInvalidationFlag::geometry | engine::MeshInvalidationFlag::faces);
        auto node = model->node_of_mesh(standard_mesh);
        if (node.get() == nullptr) {
            continue;
        }
        auto const key_count = static_cast<std::int32_t>(node->rotation_keys.size());
        if (key_count < 1) {
            continue;
        }
        for (std::uint32_t key_index = 0; key_index != static_cast<std::uint32_t>(key_count); ++key_index) {
            auto& frame = node->rotation_keys[key_index];
            if (!(std::fabs(frame.key.axis.y) > 0.99f)) {
                continue;
            }
            node->flags |= engine::NodeFlag::rotation_keys_invalid;
            frame.key.set_angle(-frame.key.angle);
            changed = true;
        }
    }
    if (changed) {
        model->build_key_caches();
    }
}

namespace {
constexpr engine::ShaderFlag resource_shader_flags{};

constexpr auto resource_object_flags = engine::GameObjectFlag::visible_children;
}

void CoasterIntern::load_collision_resource(engine::JobState* job_state, PathTable* table, engine::File* file, engine::SharedResourceKey const* key,
                                              CoasterStyleSettings* settings, ModuleEntry* options, std::shared_ptr<FinalRenderSharedResource>& resource) {
    auto loaded = load_final_render_collision_resource(job_state, file, key, table, settings, &resource_shader_flags, &resource_object_flags, options);
    resource = std::move(loaded);
}

void CoasterIntern::load_nlpm_device_part(engine::JobState* job_state, PathTable* table, engine::FilePath* path, engine::SharedResourceKey const* key,
                                            CoasterStyleSettings* settings, ModuleEntry* options, std::shared_ptr<FinalRenderSharedResource>& resource) {
    auto file = engine::open_file(*path);
    if (file == nullptr) {
        return;
    }
    load_collision_resource(job_state, table, file.get(), key, settings, options, resource);
}

void CoasterIntern::load_nlpmx_device_part(engine::JobState* job_state, PathTable* table, engine::FilePath* path, engine::SharedResourceKey const* key,
                                             CoasterStyleSettings* settings, ModuleEntry* options, std::shared_ptr<FinalRenderSharedResource>& resource) {
    engine::FilePath resolved = *path;
    resolved.remove_extension();
    resolve_model_file_path(&resolved, false);
    if (resolved.text.empty()) {
        return;
    }
    ModelFileStamps stamps = {};
    engine::FilePath cache_path = resolved;
    cache_path.remove_extension();
    cache_path.append(NLPM_EXTENSION);
    engine::IntrusivePointer<engine::File> file;
    auto* const manager = cache_file_manager.get();
    if (manager != nullptr && stamps.compute(&resolved, path)) {
        file = manager->read_cached_file(&cache_path, true, MODEL_CACHE_HEADER_SIZE, &stamps);
    }
    if (file == nullptr) {
        {
            engine::JobUsedInScope const used_in_scope(*job_state, cache_path);
            ProgMeshCreationHandle handle(false);
            auto const identity = engine::Matrix4x3rm<float>::identity();
            if (!handle.begin(job_state, &resolved, MeshVariantOption::body, options->static_object, &identity)) {
                return;
            }
            wait_for_prog_mesh_creation(&handle);
            if (!handle.prepare_levels(job_state, path)) {
                return;
            }
            file = engine::intern::create_memory_file(cache_path, 0, nullptr, false);
            if (!handle.write(job_state, file.get())) {
                return;
            }
            auto* const writer = cache_file_manager.get();
            if (writer != nullptr) {
                writer->write_cached_file(file.get(), &cache_path, MODEL_CACHE_HEADER_SIZE, &stamps);
            }
        }
    }
    load_collision_resource(job_state, table, file.get(), key, settings, options, resource);
}

void CoasterIntern::load_model_device_part(engine::JobState* job_state, PathTable* table, engine::FilePath* path, engine::Matrix4x3rm<float>* frame,
                                             engine::SharedResourceKey const* key, CoasterStyleSettings* settings, ModuleEntry* options,
                                             std::shared_ptr<FinalRenderSharedResource>& resource) {
    engine::SceneLoadOptions load_options;
    load_options.first = true;
    load_options.lightwave_scene_option = options->replacements.empty() ? 1 : 0;
    engine::FilePath directory;
    path->get_directory(directory);
    auto model_reference = engine::load_scene_model(*job_state, *path, directory, &load_options);
    if (model_reference.get() == nullptr) {
        return;
    }
    auto* const model = model_reference.get();
    if (options->mirrored) {
        mirror_model_along_x(model);
    }
    apply_module_entry_nodes(model, options);
    remove_degenerate_meshes(model, path);
    TemplateCollision collision;
    collision.build_collision_nodes(model, 1);
    FinalRenderModelFlags model_flags = {};
    create_final_render_objects_from_model(job_state, table, model,
                                           settings, &model_flags, nullptr);
    if (options->static_object) {
        std::int32_t const optimize_flags = 0;
        model->optimize_meshes(&optimize_flags, nullptr);
        model->merge_meshes();
    } else {
        merge_nodes_sharing_parent(model, true, nullptr, nullptr);
    }
    apply_box_texture_mapping(model, {.offset_position = {.x = frame->rows[0][3], .y = frame->rows[1][3], .z = frame->rows[2][3]}, .randomizes_offset = true});
    optimize_model_meshes(model, path);
    assign_wheel_detail_ranges(model);
    build_wheel_spin_keys(model, path);
    engine::ShaderFlag const shader_flags{};
    auto const object_flags = engine::GameObjectFlag::visible_children;
    auto* const instance = new engine::RenderMovingObject(*job_state, &shader_flags, &object_flags, model);
    engine::IntrusivePointer<engine::RefObject> moving(static_cast<engine::RefObject*>(instance));
    model_reference.reset();
    resource = std::make_shared<FinalRenderSharedResource>(moving.get());
    if (!collision.is_empty()) {
        resource->collision = std::make_unique<TemplateCollision>(collision);
    }
    engine::register_shared_resource(*key, resource);
    shared_objects.push_back(resource);
}

void CoasterIntern::build_segment_quad_entities(engine::JobState* job_state, SteelCatwalkSurface surface, PathTable* table, Track const* track,
                                                  CoasterStyleSettings const* settings, std::vector<SegmentQuad>* quads, std::uint32_t first_color,
                                                  std::uint64_t second_color, bool reflective, bool builds_occluder) {
    if (quads->empty()) {
        return;
    }
    auto* const style_settings = const_cast<CoasterStyleSettings*>(settings);
    auto const catwalk_second_color = static_cast<std::uint32_t>(second_color);
    if (track != nullptr && track->is_movable_branch()) {
        auto entity =
            create_steel_catwalk_moveable(job_state, surface, table, style_settings, quads, first_color, catwalk_second_color, reflective, builds_occluder);
        track->host_object(static_cast<engine::GameObject*>(entity.get()));
        return;
    }
    auto entity = create_steel_catwalk_static(job_state, surface, table, style_settings, quads, first_color, catwalk_second_color, reflective, builds_occluder);
    if (entity.get() == nullptr) {
        return;
    }
    append_render_entity(entity.get());
}

namespace {
constexpr auto MINIMUM_EXTENT = 0.1;
}

void CoasterIntern::build_special_track_buildings(engine::JobState* job_state, PathTable* table, NLSpecialTrack const* special_track) {
    auto* const coaster = owner_coaster;
    if (coaster == nullptr) {
        return;
    }
    SpecialTrackBuilding building;
    auto* const style = coaster->style.get();
    auto* const track_style = style->track_style.get();
    auto const inverted = track_style->core.inverted;
    auto const wooden_track = track_style->core.wooden_track;
    auto const extra_width = static_cast<float>(style->transfer.extra_width);
    auto const type = special_track->special_track_type();
    float offset_y = 0;
    float offset_x = 0;
    float offset_z = 0;
    float extent_x = 0;
    float extent_z = 0;
    if (type == SpecialTrackType::switch_track_fork || type == SpecialTrackType::switch_track_merge) {
        offset_y = static_cast<float>(style->transfer.switch_y);
        building.offset_y = offset_y;
        auto* const switch_track = special_track->as_switch_track();
        if (switch_track == nullptr) {
            return;
        }
        if (switch_track->display_structure != 0) {
            return;
        }
        auto const& special_parameters = track_style->special_tracks;
        auto const shift_distance = special_parameters.shift_distance;
        auto const doubled_shift = static_cast<double>(static_cast<float>(shift_distance + shift_distance));
        auto const motion = switch_track->motion;
        auto const shift_as_double = motion == SwitchMotion::shift ? doubled_shift : 0.0;
        if (motion != SwitchMotion::shift) {
            return;
        }
        auto const mirrored = switch_track->mirrored;
        auto const extra_width_as_double = static_cast<double>(extra_width);
        if (mirrored == SwitchTrackSides::left_and_right) {
            auto const radius = special_parameters.switch_two_sided_radius;
            auto const sine = std::sin(special_parameters.switch_two_sided_angle);
            auto const cosine = std::cos(special_parameters.switch_two_sided_angle);
            auto const swing = radius * (1.0 - cosine) * 2.0 + shift_as_double;
            extent_x = static_cast<float>(swing + static_cast<double>(extra_width + extra_width));
            extent_z = static_cast<float>(radius * sine + -1.0);
            building.extent_x = extent_x;
            building.extent_z = extent_z;
            building.offset_x = 0;
            building.valid = true;
            offset_x = 0;
            offset_z = 0;
        } else if (mirrored == SwitchTrackSides::straight_and_right || mirrored == SwitchTrackSides::straight_and_left) {
            auto const radius = special_parameters.switch_one_sided_radius;
            auto const sine = std::sin(special_parameters.switch_one_sided_angle);
            auto const cosine = std::cos(special_parameters.switch_one_sided_angle);
            auto const lateral = radius * (1.0 - cosine) + extra_width_as_double;
            if (mirrored == SwitchTrackSides::straight_and_right) {
                extent_x = static_cast<float>(shift_as_double + extra_width_as_double + lateral);
            } else {
                extent_x = static_cast<float>(shift_as_double + lateral + extra_width_as_double);
            }
            extent_z = static_cast<float>(radius * sine + -1.0);
            building.extent_x = extent_x;
            building.extent_z = extent_z;
            auto const extent_x_as_double = static_cast<double>(extent_x);
            if (mirrored == SwitchTrackSides::straight_and_right) {
                offset_x = static_cast<float>(extent_x_as_double * 0.5 - extra_width_as_double - shift_distance);
            } else {
                offset_x = static_cast<float>(extent_x_as_double * -0.5 + shift_distance + extra_width_as_double);
            }
            offset_z = static_cast<float>(switch_track->negated_end_height_sum * -0.5);
            building.offset_x = offset_x;
            building.offset_z = offset_z;
            building.valid = true;
        } else {
            return;
        }
    } else if (type == SpecialTrackType::transfer_table) {
        auto* const table_track = special_track->as_transfer_table_special_track();
        if (table_track == nullptr) {
            return;
        }
        if (table_track->display_structure != 0) {
            return;
        }
        auto const state_count = table_track->table_state_count;
        auto const table_length = table_track->table_length;
        auto const lane_spacing = table_track->lane_spacing;
        offset_y = static_cast<float>(style->transfer.y);
        extent_x = static_cast<float>(lane_spacing * static_cast<double>(state_count - 1) + static_cast<double>(extra_width + extra_width));
        extent_z = static_cast<float>(table_length + -1.0);
        building.extent_x = extent_x;
        building.extent_z = extent_z;
        building.valid = true;
        building.track_mount = style->transfer.track_mount;
        building.offset_y = offset_y;
        building.mount_height = static_cast<float>(style->transfer.track_mount_y);
        auto const branch = static_cast<std::int64_t>(table_track->table_branch);
        if (branch == -1) {
            building.track_slot = -1;
        } else {
            auto const& branches = table_track->branch_tracks;
            ASSERT_VECTOR_INDEX(static_cast<std::size_t>(branch), branches.size());
            building.track_slot = coaster->index_of_base_track(branches[branch].get());
        }
    } else {
        return;
    }
    auto const extent_x_as_double = static_cast<double>(extent_x);
    auto const extent_z_as_double = static_cast<double>(extent_z);
    if (!(extent_x_as_double > MINIMUM_EXTENT && extent_z_as_double > MINIMUM_EXTENT)) {
        return;
    }
    engine::Matrix4x3rm<float> frame;
    engine::convert<float, double>(special_track->frame, frame);
    frame.translate_locally(offset_x, offset_y, offset_z);
    building.inverted = inverted;
    building.wooden_track = wooden_track;
    place_special_track_building(job_state, this, table, coaster, &frame, &building);
}

namespace {
constexpr auto ROW_SPACING = -0.9;

constexpr auto HALF = 0.5;

constexpr auto LEAF_OFFSET = 0.325f;

struct GateRows {
    engine::JobState* job_state;
    CoasterIntern* intern;
    PathTable* table;
    NLSection* section;
    Track const* track;
    StationGatesDevice* gates;
    StationLayout const* layout;
    CoasterStyleSettings* station_settings;
    std::vector<StationMeshPair>* mesh_pairs;
    double section_length;
    float gate_x;
    float gate_y;
    bool mirrored;
    bool leaf_sides_swapped;

    static engine::Matrix4x3rm<float> gate_local_frame(float x, float y, float z, bool mirrored) {
        engine::Matrix4x3rm<float> frame = {{{{1.0f, 0.0f, 0.0f, x}, {0.0f, 1.0f, 0.0f, y}, {0.0f, 0.0f, 1.0f, z}}}};
        if (mirrored) {
            frame.rotate_locally_around_y(engine::radians(180.0f));
        }
        return frame;
    }

    std::uint32_t row_color() const {
        return section->settings.station_colors[1].channels;
    }

    void build_leaf(std::int32_t base_index, std::int32_t rows, std::int32_t row, double row_position) const {
        auto const fraction = static_cast<float>(row_position / section_length);
        engine::Matrix4x3rm<float> frame_a;
        layout->fraction_frame(frame_a, fraction, true);
        engine::FilePath path;
        float leaf_z = 0;
        auto right_leaf = ((row & 1) != 0) != leaf_sides_swapped;
        if (rows == 3) {
            right_leaf = (row == 2) != leaf_sides_swapped;
        } else if (rows == 1) {
            right_leaf = !leaf_sides_swapped;
        }
        if (right_leaf) {
            engine::FilePath decoded("base:data/stations/standard/gate_right.lws");
            path.assign_moved(decoded);
            leaf_z = LEAF_OFFSET;
        } else {
            engine::FilePath decoded("base:data/stations/standard/gate_left.lws");
            path.assign_moved(decoded);
            leaf_z = -LEAF_OFFSET;
        }
        auto const local = gate_local_frame(gate_x, gate_y, mirrored ? -leaf_z : leaf_z, mirrored);
        ModuleEntry options;
        options.new_specular = false;
        auto frame = frame_a * local;
        intern->build_device_part_mesh(job_state, table, track, gates, &path, &frame, station_settings, 1.0f, 0,
                                       (base_index + row) % 3, &options);
    }

    void build_separator_pair(double row_position, bool with_ends, float end_width) const {
        auto const fraction = static_cast<float>(row_position / section_length);
        engine::Matrix4x3rm<float> frame_b;
        layout->fraction_frame(frame_b, fraction, true);
        auto const local = gate_local_frame(gate_x, gate_y, 0.0f, mirrored);
        ScopedCreationMeshBuilder first;
        ScopedCreationMeshBuilder second;
        auto frame = frame_b * local;
        if (with_ends) {
            build_row_separator_end_mesh(job_state, first.builder, table, row_color(), &frame, false, end_width);
            frame = frame_b * local;
            build_row_separator_end_mesh(job_state, second.builder, table, row_color(), &frame, true, end_width);
        } else {
            build_row_separator_mesh(job_state, table, first.builder, row_color(), &frame, false);
            first.builder->mesh->remove_unreferenced_vertices();
            frame = frame_b * local;
            build_row_separator_mesh(job_state, table, second.builder, row_color(), &frame, true);
            second.builder->mesh->remove_unreferenced_vertices();
        }
        mesh_pairs->emplace_back(first.builder->mesh.get(), second.builder->mesh.get());
    }
};
}

void CoasterIntern::build_station_gate_meshes(engine::JobState* job_state, PathTable* table, CoasterStyleSettings* settings, NLSection* section,
                                                StationPair* pair, StationGatesDevice* gates, bool mirrored) {
    auto const second_color = section->settings.station_colors[2].channels;
    auto const* const track = section->track();
    auto const section_length = section->SectionOrSegment::length(TrackTrace::station_spline);
    auto const* const style = section->coaster->style.get();
    auto const station_x = style->station.x;
    auto const station_y = style->station.y;
    std::vector<StationMeshPair> mesh_pairs;
    StationLayout layout(section, pair);
    StationGateExtents extents;
    extents.compute(&layout);
    if (gates != nullptr) {
        CoasterStyleSettings station_settings = *settings;
        station_settings.text = "AUTOMETAL";
        station_settings.internal_color = second_color;
        auto const* const layout_coaster = layout.section->coaster;
        auto const layout_length = layout.section->length(TrackTrace::station_spline);
        auto const cars = style->station.gate_car_count(section->coaster->train_setup().cars_per_train);
        if (cars != 0) {
            auto const row_offset = static_cast<double>(style->station.rows_per_car) * ROW_SPACING + style->station.gate_z_car_distance;
            auto const side_x = mirrored ? extents.gate_x : -extents.gate_x;
            auto const gate_offset = static_cast<double>(side_x) + station_x;
            auto const* const layout_style = layout_coaster->style.get();
            auto const spread_cars = static_cast<float>(layout_style->station.gate_car_count(layout_coaster->train_setup().cars_per_train) - 1);
            auto const spread = layout_style->station.gate_z_car_distance * spread_cars;
            auto const half_length = layout_length * HALF + layout_style->train_shape.station_center_distance;
            auto const centered = spread * HALF + half_length;
            auto const front = layout_style->station.gate_z_front_offset + centered;
            auto car_start = static_cast<double>(static_cast<float>(front));
            GateRows const rows_builder = {
                .job_state = job_state,
                .intern = this,
                .table = table,
                .section = section,
                .track = track,
                .gates = gates,
                .layout = &layout,
                .station_settings = &station_settings,
                .mesh_pairs = &mesh_pairs,
                .section_length = section_length,
                .gate_x = static_cast<float>(gate_offset),
                .gate_y = station_y,
                .mirrored = mirrored,
                .leaf_sides_swapped = mirrored != style->station.gate_pivot_inner_side,
            };
            auto const end_width = static_cast<float>(row_offset);
            auto const last_car = cars - 1;
            std::int32_t base_index = 0;
            for (std::int32_t car = 0; car != cars; ++car) {
                auto const rows = car == 0 ? style->station.rows_per_front_car : style->station.rows_per_car;
                if (rows >= 1) {
                    auto row_position = car_start;
                    for (std::int32_t row = 0; row != rows; ++row) {
                        rows_builder.build_leaf(base_index, rows, row, row_position);
                        row_position = row_position + ROW_SPACING;
                    }
                    base_index = base_index + rows;
                }
                auto separator_position = car_start + (-0.325) + (-0.125) + 0.9;
                for (std::int32_t row = 0; row != rows + 1; ++row) {
                    auto const closes_last_car = car == last_car && rows == row;
                    auto const builds = (car | row) == 0 || closes_last_car || (row != 0 && row < rows);
                    if (builds) {
                        rows_builder.build_separator_pair(separator_position, false, end_width);
                    }
                    separator_position = separator_position + ROW_SPACING;
                }
                auto const row_count = static_cast<double>(rows);
                if (car < last_car && row_offset > 0) {
                    auto const rows_span = row_count * ROW_SPACING;
                    auto const shifted = car_start + 0.325;
                    auto const spanned = shifted + rows_span;
                    auto const reduced = row_offset * -0.5 + spanned;
                    auto const closed = reduced + 0.125;
                    rows_builder.build_separator_pair(closed, true, end_width);
                }
                auto const advanced = row_count * ROW_SPACING + car_start;
                car_start = advanced - row_offset;
            }
        }
    }
    for (auto const& mesh_pair : mesh_pairs) {
        if (mesh_pair.first == nullptr) {
            continue;
        }
        engine::IntrusivePointer<FinalRenderStationGateObject> const object{new FinalRenderStationGateObject};
        object->build(job_state, table, settings, mesh_pair.first.get(), mesh_pair.second.get());
        append_to_render_entities(render_entities, object.get());
    }
}

namespace {
constexpr auto POLE_BEAM_SIZE = 0.015f;

constexpr auto free_node_flags = static_cast<SupportFlag>(0x44000000U);

constexpr auto pole_beam_flags_base = free_node_flags | SupportFlag::open_caps_for_lods | SupportFlag::absolute_roll;

constexpr std::int32_t pole_beam_type = 1;

constexpr std::int32_t scene_object_load_mode = 3;

constexpr std::int32_t INSTANCE_PROGRESS_STEPS = 100;

constexpr std::int32_t INSTANCE_PROGRESS_BEFORE_CREATION = 99;

constexpr std::int32_t SCENE_OBJECT_PROGRESS_STEPS = 2;
}

void CoasterIntern::build_roof_object(engine::JobState* job_state, engine::Vector3<float> const* position) {
    auto step = job_state->begin_progress_step(SCENE_OBJECT_PROGRESS_STEPS);
    step.set(1, nullptr);
    auto* const park = owner_coaster->park;
    std::shared_ptr<NLSceneObject> scene_object;
    {
        engine::FilePath path("base:data/objects/Station Ambience Sound/Station Ambience Sound.nl2sco");
        std::int32_t result = 0;
        scene_object = park->load_scene_object(*job_state, path, scene_object_load_mode, nullptr, &result);
    }
    step.set(1, nullptr);
    if (scene_object.get() == nullptr) {
        return;
    }
    auto instance_step = job_state->begin_progress_step(INSTANCE_PROGRESS_STEPS);
    instance_step.set(INSTANCE_PROGRESS_BEFORE_CREATION, nullptr);
    SceneObjectInstanceArguments arguments;
    arguments.position = *position;
    auto reference = scene_object.get()->create_instance(job_state, &arguments);
    instance_step.set(1, nullptr);
    auto* const instance = reference.get();
    if (instance == nullptr) {
        return;
    }
    instance->update_transform(job_state);
    add_scene_object_instance(instance);
    engine::IntrusivePointer<StationAmbienceSoundsHandlerEntity> const handler(new StationAmbienceSoundsHandlerEntity(this, nullptr, instance));
    link_entity(handler.get());
}

void CoasterIntern::build_roof_support_object(engine::JobState* job_state, Supports* supports, engine::Vector3<float> const* position, StationLampKind kind,
                                                float first, float second) {
    std::shared_ptr<NLSceneObject> scene_object;
    auto step = job_state->begin_progress_step(SCENE_OBJECT_PROGRESS_STEPS);
    step.set(1, nullptr);
    auto* const park = owner_coaster->park;
    engine::FilePath path;
    if (kind >= StationLampKind::light_and_effect && kind <= StationLampKind::light_only_with_shadows) {
        engine::FilePath decoded;
        switch (kind) {
        case StationLampKind::light_and_effect:
            decoded = engine::FilePath("base:data/objects/Station Lamp/Station Lamp light and effect.nl2sco");
            break;
        case StationLampKind::effect_only:
            decoded = engine::FilePath("base:data/objects/Station Lamp/Station Lamp effect only.nl2sco");
            break;
        case StationLampKind::light_only:
            decoded = engine::FilePath("base:data/objects/Station Lamp/Station Lamp light only.nl2sco");
            break;
        default:
            decoded = engine::FilePath("base:data/objects/Station Lamp/Station Lamp light only w shadows.nl2sco");
            break;
        }
        path.assign_moved(decoded);
    }
    if (!path.text.empty()) {
        std::int32_t result = 0;
        scene_object = park->load_scene_object(*job_state, path, scene_object_load_mode, nullptr, &result);
    }
    step.set(1, nullptr);
    if (scene_object.get() == nullptr) {
        return;
    }
    auto instance_step = job_state->begin_progress_step(INSTANCE_PROGRESS_STEPS);
    instance_step.set(INSTANCE_PROGRESS_BEFORE_CREATION, nullptr);
    engine::Vector3<float> raised = *position;
    if (first > 0.0f) {
        raised.y = raised.y - first;
        if (static_cast<double>(first) > 0.01) {
            auto const group = support_flags_from_properties(0);
            auto const node_flags = free_node_flags;
            auto* const start = supports->add_free_support_node(*position, &node_flags);
            auto* const end = supports->add_free_support_node(raised, &node_flags);
            auto const beam_flags = group | pole_beam_flags_base;
            supports->add_beam(start, end, pole_beam_type, &beam_flags, POLE_BEAM_SIZE, POLE_BEAM_SIZE, 0.0f, 0xff0a0a0aU);
        }
    }
    SceneObjectInstanceArguments arguments;
    arguments.position = raised;
    auto reference = scene_object.get()->create_instance(job_state, &arguments);
    instance_step.set(1, nullptr);
    auto* const instance = reference.get();
    if (instance == nullptr) {
        return;
    }
    instance->add_light_radius(second);
    std::uint32_t const layers = 0x10000;
    instance->set_render_flags(&layers);
    instance->update_transform(job_state);
    add_scene_object_instance(instance);
    auto const light_only = kind == StationLampKind::light_only || kind == StationLampKind::light_only_with_shadows;
    engine::IntrusivePointer<StationLightHandlerEntity> const handler(new StationLightHandlerEntity(this, nullptr, instance, light_only));
    link_entity(handler.get());
}

namespace {
constexpr std::uint64_t SEGMENTS_PROGRESS_COUNT = 8;

constexpr std::uint64_t SECTIONS_PROGRESS_COUNT = 2;

SectionDevices section_devices(NLSection const* section) {
    return {
        .friction_tires = section->has_friction_tires(),
        .linear_motors = section->has_linear_motors(),
        .friction_brakes = section->has_friction_brakes(),
        .magnetic_brakes = section->has_magnetic_brakes(),
    };
}
}

void CoasterIntern::build_track_section_meshes(engine::JobState* job_state, PathTable* table, Track const* track,
                                                 std::vector<TrackAttachmentRecord> const* attachment_records) {
    auto* const coaster = owner_coaster;
    if (coaster == nullptr) {
        return;
    }
    auto* const coaster_style = coaster->style.get();
    auto* const track_style = coaster_style->track_style.get();
    auto const* const segmentation = track->segmentation();
    auto const operating_mode = coaster->operating_mode;
    auto step = job_state->begin_progress_step(10);
    step.set(SEGMENTS_PROGRESS_COUNT, nullptr);
    TrackAttachmentCollection collection(track, attachment_records);
    {
        auto const segment_total = static_cast<std::int32_t>(segmentation->segments.size());
        auto segments_step = job_state->begin_progress_step(signed_total(segment_total));
        if (segment_total >= 1) {
            auto const count = static_cast<std::uint32_t>(segment_total);
            auto const last_index = count - 1;
            for (std::uint64_t index = 0; index != count; ++index) {
                segments_step.set(1, nullptr);
                auto* const segment = segmentation->segments.data()[index];
                TrackEndConnection previous_connection;
                TrackEndConnection next_connection;
                Segment* previous_segment = nullptr;
                Segment* next_segment = nullptr;
                auto load_next = false;
                if (index == 0) {
                    if (!track->is_closed_circuit()) {
                        previous_connection = track->previous_end_connection();
                        previous_segment = nullptr;
                    } else {
                        previous_segment = segmentation->segments.data()[last_index];
                    }
                    load_next = index < last_index;
                } else {
                    previous_segment = segmentation->segments.data()[index - 1];
                    load_next = index < last_index;
                }
                if (load_next) {
                    next_segment = segmentation->segments.data()[index + 1];
                } else if (track->is_closed_circuit()) {
                    next_segment = segmentation->segments.data()[0];
                } else {
                    next_connection = track->next_end_connection();
                    next_segment = nullptr;
                }
                if (previous_segment == nullptr) {
                    previous_segment = coaster->last_segment_of_previous_track(track);
                }
                if (next_segment == nullptr) {
                    next_segment = coaster->first_segment_of_next_track(track);
                }
                auto const previous_hidden = previous_segment != nullptr && previous_segment->settings.hidden;
                auto const next_hidden = next_segment != nullptr && next_segment->settings.hidden;
                auto const start_distance = track->trace_distance(TrackTrace::center, {.value = segment->range.range_start.value});
                auto const end_distance = track->trace_distance(TrackTrace::center, {.value = segment->range.range_end.value});
                auto const track_length = track->trace_length(TrackTrace::center);
                auto const range_over_end = segment->range.range_over_end;
                auto const length = track_distance_ahead(range_over_end, segment->range.track.is_closed_circuit(), track_length,
                                                         start_distance, end_distance);
                if (!(length > 0.0)) {
                    continue;
                }
                if (segment->settings.hidden) {
                    continue;
                }
                auto piece_count = track_style->piece_count(track_style->mapped_slot(segment), length);
                if (piece_count >= 2) {
                    piece_count = track_style->recount_pieces(job_state, piece_count, segment, coaster, attachment_records, start_distance, length,
                                                              track_length);
                }
                auto piece_start = segment_boundary_position(0, piece_count, track_length, length, start_distance, end_distance);
                OptionNames options;
                owner_coaster->collect_options(&options);
                auto const previous_for_pieces = previous_segment;
                auto pieces_step = job_state->begin_progress_step(signed_total(piece_count));
                auto const last_piece = piece_count - 1;
                if (last_piece < 0) {
                    continue;
                }
                auto accumulated_length = 0.0;
                for (std::int32_t piece = 0; piece != piece_count;) {
                    auto const current_start = piece_start;
                    pieces_step.set(1, nullptr);
                    auto const next_piece = piece + 1;
                    auto const piece_end = segment_boundary_position(next_piece, piece_count, track_length, length, start_distance, end_distance);
                    auto const piece_range_over_end = segment->range.range_over_end;
                    auto const piece_closed_circuit = segment->range.track.is_closed_circuit();
                    auto const piece_length = track_distance_ahead(piece_range_over_end, piece_closed_circuit, track_length, current_start, piece_end);
                    collection.add_segment_spans(job_state, segment, attachment_records, piece_length, current_start);
                    TrackSegmentBuildContext context(&options, &collection, coaster_style->track_style);
                    auto const is_last_piece = index == last_index && piece == last_piece;
                    context.settings().assign(coaster->style_settings);
                    segment->settings.apply_overrides(&context.settings());
                    if (!track->is_closed_circuit()) {
                        auto start_open = false;
                        if ((static_cast<std::uint32_t>(index) | static_cast<std::uint32_t>(piece)) == 0) {
                            if (track->is_movable_branch() || previous_connection.is_empty()) {
                                start_open = true;
                            } else {
                                start_open = previous_connection.is_open();
                            }
                        }
                        context.open_start = start_open;
                        auto end_open = false;
                        if (is_last_piece) {
                            if (track->is_movable_branch() || next_connection.is_empty()) {
                                end_open = true;
                            } else {
                                end_open = next_connection.is_open();
                            }
                        }
                        context.open_end = end_open;
                    }
                    if (piece == 0 && previous_hidden) {
                        context.open_start = true;
                    }
                    if (next_hidden && piece == last_piece) {
                        context.open_end = true;
                    }
                    auto const* const section = segment->section;
                    context.section_devices = section_devices(section);
                    context.chain_lift = section->is_chain_lift();
                    context.anti_rollback = section->shows_anti_rollback(operating_mode == OperatingMode::maintenance_guarded);
                    if (piece != 0) {
                        context.previous_section_devices = context.section_devices;
                    } else if (previous_for_pieces != nullptr) {
                        context.previous_section_devices = section_devices(previous_for_pieces->section);
                    } else {
                        context.previous_connection = previous_connection;
                    }
                    if (piece != last_piece) {
                        context.next_section_devices = context.section_devices;
                    } else if (next_segment != nullptr) {
                        context.next_section_devices = section_devices(next_segment->section);
                    } else {
                        context.next_connection = next_connection;
                    }
                    context.previous_slot = -1;
                    auto const current_slot = track_style->mapped_slot(segment);
                    context.current_slot = current_slot;
                    context.next_slot = -1;
                    if (piece != 0) {
                        context.previous_slot = current_slot;
                    } else if (previous_for_pieces != nullptr) {
                        context.previous_slot = track_style->mapped_slot(previous_for_pieces);
                    }
                    if (next_piece < piece_count) {
                        context.next_slot = current_slot;
                    } else if (next_segment != nullptr) {
                        context.next_slot = track_style->mapped_slot(next_segment);
                    }
                    auto const estimate_raw = static_cast<std::int32_t>(std::ceil(piece_length / 0.28));
                    auto const estimate = estimate_raw > 1 ? estimate_raw : 1;
                    context.point_count = track->point_count_for_rotation(estimate, track_length, piece_length, current_start, piece_end);
                    TrackEndExtents extents;
                    track->end_extents(extents);
                    auto const first_open = context.open_start;
                    auto const second_open = context.open_end;
                    context.end_extents.first_lateral = first_open ? extents.first_lateral : 0.0;
                    context.end_extents.second_lateral = second_open ? extents.second_lateral : 0.0;
                    context.end_extents.first_slope = first_open ? extents.first_slope : 0.0;
                    context.end_extents.second_slope = second_open ? extents.second_slope : 0.0;
                    context.end_extents.first_shift = first_open ? extents.first_shift : 0.0;
                    context.end_extents.second_shift = second_open ? extents.second_shift : 0.0;
                    context.end_extents.first_radius = first_open ? extents.first_radius : 0.0;
                    context.end_extents.first_radius_offset = first_open ? extents.first_radius_offset : 0.0;
                    context.end_extents.second_radius = second_open ? extents.second_radius : 0.0;
                    context.end_extents.second_radius_offset = second_open ? extents.second_radius_offset : 0.0;
                    track->end_skews(&context.start_skew, &context.end_skew);
                    build_segment_slot_objects(job_state, table, segment, &context, attachment_records, piece_length, current_start,
                                               piece_end, accumulated_length);
                    accumulated_length += piece_length;
                    piece_start = piece_end;
                    piece = next_piece;
                }
            }
        }
    }
    step.set(SECTIONS_PROGRESS_COUNT, nullptr);
    auto const section_count = static_cast<std::int32_t>(segmentation->sections.size());
    auto sections_step = job_state->begin_progress_step(signed_total(section_count));
    if (section_count >= 1) {
        auto const count = static_cast<std::uint32_t>(section_count);
        for (std::uint64_t index = 0; index != count; ++index) {
            sections_step.set(1, nullptr);
            auto* const section = segmentation->sections.data()[index];
            if (section == nullptr) {
                continue;
            }
            build_section_device_meshes(job_state, table, track, section, &collection);
        }
    }
}

namespace {
void place_bolts(engine::JobState* job_state, PathTable* table, Track const* track, engine::Matrix4x3rm<float> const* frame, float scale,
                 SlotBuildBase const* lists) {
    std::vector<engine::IntrusivePointer<engine::GameObject>> objects;
    GameObjectRegistrationTarget target = {.track_host = nullptr, .render_entities = nullptr, .children = &objects, .parent = nullptr};
    std::vector<BoltInstance> instances;
    for (auto const& bolt : lists->module_lists.bolts) {
        BoltInstance instance;
        instance.position = bolt.position;
        instance.direction = bolt.direction;
        instance.size = bolt.size * 0.5f;
        instance.nut = bolt.nut;
        instances.push_back(instance);
    }
    std::uint32_t const render_layers = 0x10000;
    BoltPlacementOptions const options;
    engine::Vector3<float> const unit_scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    target.place_bolt_instances(&instances, job_state, table, &render_layers, frame, &options, &unit_scale, scale, 1.0f);
    for (auto const& object : objects) {
        track->host_object(object.get());
    }
}
}

void CoasterIntern::place_slot_modules(engine::JobState* job_state, PathTable* table, Track const* track, TrackStyle const* style,
                                         Segment const* segment, engine::Matrix4x3rm<float> const* frame, CoasterStyleSettings* settings, double distance,
                                         Device* device, SlotBuildBase const* lists) {
    float scale = 1.0f;
    auto const option_flag = segment->settings.has_tunnel();
    if (option_flag) {
        track->step_attributes_at_distance(TrackTrace::center, distance, nullptr, &scale);
    }
    for (auto const& module : lists->module_lists.modules) {
        if (module.path.text.empty()) {
            continue;
        }
        engine::FilePath resolved;
        if (module.path.is_absolute_or_protocol()) {
            resolved.assign(module.path);
        } else {
            resolved.assign(style->core.data_folder);
            resolved.append_path(module.path);
        }
        resolve_model_file_path(&resolved, true);
        ModuleEntry placed = module;
        placed.new_specular = style->core.new_specular;
        auto transform = *frame * module.transform;
        build_device_part_mesh(job_state, table, track, device, &resolved, &transform, settings, scale, option_flag, 0, &placed);
    }
    if (!lists->module_lists.bolts.empty()) {
        place_bolts(job_state, table, track, frame, scale, lists);
    }
    if (lists->module_lists.beams.empty()) {
        return;
    }
    CreationMeshBuilder builder;
    builder.push_matrix();
    builder.multiply(*frame);
    engine::IntrusivePointer<engine::Material> material;
    for (auto const& beam : lists->module_lists.beams) {
        if (material == nullptr) {
            material = engine::Material::create();
            material->set_name_text(beam.material == BeamMaterial::main ? "AUTOMAIN" : "AUTOTIE");
        }
        auto const options = beam.rounded ? BoxBeamOption::octagonal : BoxBeamOption{};
        builder.add_box_beam(material.get(), options, beam.from, beam.to, beam.width, beam.height, 0.0f, beam.has_start_bevel, beam.start_bevel,
                             beam.has_end_bevel, beam.end_bevel);
    }
    builder.pop_matrix();
    apply_box_texture_mapping(builder.mesh.get(), {});
    engine::IntrusivePointer<engine::Model> model(new engine::Model());
    model->add_mesh(builder.mesh.get());
    model->update_material_list();
    FinalRenderModelFlags model_flags = {};
    model_flags.apply_level_of_detail_flags(ModelColorDetail::full);
    create_final_render_objects_from_model(job_state, table, model.get(), settings, &model_flags, nullptr);
    auto const secondary = builder.mesh->create_secondary_mesh(false);
    auto const attach_element = [&](NLFinalRenderElement& element, bool static_object) {
        engine::ShaderFlag attach_flags{};
        element.attach_model(job_state, table, model.get(), &attach_flags, 0, static_object);
        if (secondary != nullptr) {
            element.set_mesh_reference(secondary.get());
        }
    };
    engine::IntrusivePointer<engine::GameObject> object;
    if (!track->is_movable_branch()) {
        auto* const static_object = new FinalRenderStaticSingleObject;
        object.reset(static_object);
        attach_element(static_object->element, true);
        static_object->build_instanced_model_from_element(job_state);
    } else {
        auto* const dynamic_object = new FinalRenderDynamicSingleObject;
        object.reset(dynamic_object);
        attach_element(dynamic_object->element, false);
        dynamic_object->build_instanced_model_from_element(job_state);
    }
    if (option_flag) {
        engine::set_sky_light_factor_recursively(object.get(), scale);
    }
    track->host_object(object.get());
}

void CoasterIntern::build_steel_tunnel_piece(engine::JobState* job_state, PathTable* table, Track const* track, TunnelParameters const* parameters,
                                               CoasterStyleSettings const* settings, std::uint32_t* flags, RefObjectList* list, std::int32_t tunnel_index,
                                               TunnelType type, double piece_length, double start_position, double end_position, double offset_in_run,
                                               double run_length) {
    engine::FilePath start_path;
    engine::FilePath middle_path;
    engine::FilePath end_path;
    engine::FilePath cutout_path;
    *flags |= (*flags & 0x10) == 0 ? 0x28 : 0x20;
    start_path = engine::FilePath("base:data/coaster/steeltunnel/start_new.lwo");
    middle_path = engine::FilePath("base:data/coaster/steeltunnel/middle_new.lwo");
    end_path = engine::FilePath("base:data/coaster/steeltunnel/end_new.lwo");
    cutout_path = engine::FilePath("base:data/coaster/steeltunnel/cutout.lwo");
    *flags |= 0x100;
    auto const flags_copy = *flags;
    auto const diameter = parameters->round_radius + parameters->round_radius;
    build_tunnel_model(job_state, table, track, settings, &start_path, &middle_path, &end_path, piece_length, start_position, end_position,
                       parameters->round_center_x, parameters->round_center_y, diameter, diameter, offset_in_run, &cutout_path, &flags_copy, list,
                       tunnel_index, run_length, type);
}

void CoasterIntern::build_wooden_tunnel_piece(engine::JobState* job_state, PathTable* table, Track const* track, TunnelParameters const* parameters,
                                                CoasterStyleSettings const* settings, std::uint32_t* flags, RefObjectList* list, std::int32_t tunnel_index,
                                                TunnelType type, double piece_length, double start_position, double end_position, double offset_in_run,
                                                double run_length) {
    engine::FilePath start_path;
    engine::FilePath middle_path;
    engine::FilePath end_path;
    engine::FilePath cutout_path;
    if ((*flags & 0x10) == 0) {
        *flags |= 0x8;
    }
    *flags |= 0x20;
    start_path = engine::FilePath("base:data/coaster/woodentunnel/start.lwo");
    middle_path = engine::FilePath("base:data/coaster/woodentunnel/middle.lwo");
    end_path = engine::FilePath("base:data/coaster/woodentunnel/end.lwo");
    cutout_path = engine::FilePath("base:data/coaster/woodentunnel/cutout.lwo");
    auto const flags_copy = *flags;
    auto const diameter = parameters->round_radius + parameters->round_radius;
    auto const height = diameter * 0x1.29aca6p0f;
    auto const width = diameter * 1.25f;
    auto const center_y = parameters->round_center_y + 0x1.1dc476p-4f;
    build_tunnel_model(job_state, table, track, settings, &start_path, &middle_path, &end_path, piece_length, start_position, end_position,
                       parameters->round_center_x, center_y, width, height, offset_in_run, &cutout_path, &flags_copy, list, tunnel_index, run_length, type);
}

void CoasterIntern::build_tunnel_piece(engine::JobState* job_state, PathTable* table, Track const* track, TunnelParameters const* parameters,
                                         CoasterStyleSettings const* settings, TunnelType type, std::uint32_t const* flags, RefObjectList* list,
                                         std::int32_t tunnel_index, double piece_length, double start_position, double end_position, double offset_in_run,
                                         double run_length) {
    auto flags_copy = *flags;
    switch (type) {
    case TunnelType::round_concrete:
    case TunnelType::rectangular_concrete:
    case TunnelType::virtual_tunnel:
    case TunnelType::virtual_tunnel_without_sound:
        build_concrete_tunnel_piece(job_state, table, track, parameters, settings, &flags_copy, list, tunnel_index, type, piece_length,
                                    start_position, end_position, offset_in_run, run_length);
        return;
    case TunnelType::wooden:
        build_wooden_tunnel_piece(job_state, table, track, parameters, settings, &flags_copy, list, tunnel_index, TunnelType::wooden, piece_length,
                                  start_position, end_position, offset_in_run, run_length);
        return;
    case TunnelType::steel:
        build_steel_tunnel_piece(job_state, table, track, parameters, settings, &flags_copy, list, tunnel_index, TunnelType::steel, piece_length,
                                 start_position, end_position, offset_in_run, run_length);
        return;
    case TunnelType::none:
        return;
    }
}

void CoasterIntern::build_track_tunnel(engine::JobState* job_state, PathTable* table, Track const* track, std::uint64_t segment_index,
                                         std::uint32_t tunnel_index) {
    auto const& segments = track->segmentation()->segments;
    auto const index = static_cast<std::int32_t>(segment_index);
    auto* const segment = segments[index];
    auto const surroundings = segment_tunnel_surroundings(segment);
    auto const count = static_cast<std::int32_t>(segments.size());
    auto const wrapped_slot = [&](std::int32_t position) { return track->is_closed_circuit() ? (count + position) % count : position; };
    auto const wrapped_forward_slot = [&](std::int32_t position) { return track->is_closed_circuit() ? position % count : position; };

    std::int32_t matching_total = 1;
    Segment* matching_first = segment;
    Segment* matching_last = segment;
    std::int32_t tunneled_total = 1;
    Segment* tunneled_first = segment;
    Segment* tunneled_last = segment;
    if (count >= 2) {
        auto probe = index - 1;
        for (;;) {
            if (!track->is_closed_circuit() && probe < 0) {
                break;
            }
            auto* const neighbor = segments[wrapped_slot(probe)];
            if (neighbor->effective_tunnel_state(surroundings) != segment->effective_tunnel_state(surroundings)) {
                break;
            }
            ++matching_total;
            --probe;
            matching_first = neighbor;
            if (count == matching_total) {
                matching_total = count;
                break;
            }
        }
        auto const final_slot = count - 1;
        auto const matched_with_backward = final_slot + matching_total;
        probe = index + 1;
        auto remaining = final_slot;
        for (;;) {
            if (!track->is_closed_circuit() && probe >= count) {
                break;
            }
            auto* const neighbor = segments[wrapped_forward_slot(probe)];
            if (neighbor->effective_tunnel_state(surroundings) != segment->effective_tunnel_state(surroundings)) {
                break;
            }
            ++matching_total;
            ++probe;
            matching_last = neighbor;
            if (--remaining == 0) {
                matching_total = matched_with_backward;
                break;
            }
        }
        probe = index - 1;
        for (;;) {
            if (!track->is_closed_circuit() && probe < 0) {
                break;
            }
            auto* const neighbor = segments[wrapped_slot(probe)];
            if (neighbor->settings.tunnel == TunnelType::none) {
                break;
            }
            ++tunneled_total;
            --probe;
            tunneled_first = neighbor;
            if (count == tunneled_total) {
                break;
            }
        }
        auto const tunneled_with_backward = final_slot + tunneled_total;
        probe = index + 1;
        remaining = final_slot;
        for (;;) {
            if (!track->is_closed_circuit() && probe >= count) {
                break;
            }
            auto* const neighbor = segments[wrapped_forward_slot(probe)];
            if (neighbor->settings.tunnel == TunnelType::none) {
                break;
            }
            ++tunneled_total;
            ++probe;
            tunneled_last = neighbor;
            if (--remaining == 0) {
                tunneled_total = tunneled_with_backward;
                break;
            }
        }
    }
    if (track->is_closed_circuit()) {
        matching_total = std::min(matching_total, count);
        tunneled_total = std::min(tunneled_total, count);
    }
    auto wraps_full = false;
    if (tunneled_total == count && track->is_closed_circuit()) {
        tunneled_first = segments[0];
        tunneled_last = segments[count - 1];
        if (matching_total != count) {
            if (matching_first != segment) {
                return;
            }
        } else {
            if (index != 0) {
                return;
            }
            matching_last = tunneled_last;
        }
        wraps_full = true;
    } else if (matching_first != segment) {
        return;
    }

    auto vertical = false;
    auto const track_length = track->trace_length(TrackTrace::center);
    auto const run_start_distance = track->trace_distance(TrackTrace::center, tunneled_first->range.range_start);
    auto const run_end_distance = track->trace_distance(TrackTrace::center, tunneled_last->range.range_end);
    auto const wraps = track->is_closed_circuit() ? wraps_full || run_start_distance > run_end_distance : false;
    auto const tunnel_length = track_distance_ahead(wraps, track->is_closed_circuit(), track_length, run_start_distance, run_end_distance);
    auto const segment_start_distance = track->trace_distance(TrackTrace::center, segment->range.range_start);
    auto const segment_end_distance = track->trace_distance(TrackTrace::center, matching_last->range.range_end);
    auto const run_length = track_distance_ahead(wraps, track->is_closed_circuit(), track_length, segment_start_distance, segment_end_distance);

    auto* const coaster = owner_coaster;
    auto* const style = coaster->style.get();
    CoasterStyleSettings settings = coaster->style_settings;
    track->detect_vertical_tunnel_course(TrackTrace::center, run_length, segment_start_distance, segment_end_distance, &vertical);
    auto descending = false;
    if (vertical) {
        engine::Matrix4x3rm<double> frame;
        track->frame_at_distance(TrackTrace::center, segment_start_distance, true, frame);
        descending = frame.rows[1][1] < 0;
    }
    auto const piece_count = segment_count(SegmentRounding::nearest, run_length, 12.0);
    auto const offset_in_tunnel = track_distance_ahead(track->is_closed_circuit() && run_start_distance > segment_start_distance,
                                                       track->is_closed_circuit(), track_length, run_start_distance, segment_start_distance);
    auto const start_area = style->tunnel_opening_area(tunneled_first->settings.tunnel);
    auto const end_area = style->tunnel_opening_area(tunneled_last->settings.tunnel);
    track->apply_tunnel_sky_light(wraps_full, tunnel_length, offset_in_tunnel, run_length, segment->range.range_start.value,
                                  matching_last->range.range_end.value, start_area, end_area);
    if (piece_count - 1 < 0) {
        return;
    }
    auto const piece_length = run_length / static_cast<double>(piece_count);
    auto piece_start = segment_start_distance;
    auto* const parameters = &style->tunnel;
    auto* const list = &bounded_elements;
    for (std::int32_t piece = 0;;) {
        std::uint32_t piece_flags = (piece == 0 ? 1U : 0U) | (style->tunnel.rect_force_banking ? 0x40U : 0U);
        piece_flags |= piece == piece_count - 1 ? 2 : 0;
        piece_flags |= descending ? 4 : 0;
        piece_flags |= vertical ? 0x10 : 0;
        auto const next_piece = piece + 1;
        auto const piece_end = segment_boundary_position(next_piece, piece_count, track_length, run_length, segment_start_distance,
                                                         segment_end_distance);
        if (!track->is_movable_branch()) {
            auto const type = segment->effective_tunnel_state(surroundings);
            build_tunnel_piece(job_state, table, track, parameters, &settings, type, &piece_flags, list, static_cast<std::int32_t>(tunnel_index),
                               piece_length, piece_start, piece_end, piece_length * static_cast<double>(piece), run_length);
        }
        piece_start = piece_end;
        piece = next_piece;
        if (piece_count == next_piece) {
            break;
        }
    }
}

namespace {
constexpr auto MINIMUM_SIZE_SINGLE = 0x1p-22f;
}

void CoasterIntern::build_tunnel_model(engine::JobState* job_state, PathTable* table, Track const* track, CoasterStyleSettings const* settings,
                                         engine::FilePath const* start_path, engine::FilePath const* middle_path, engine::FilePath const* end_path,
                                         double piece_length, double start_position, double end_position, float center_x, float center_y, float width,
                                         float height, double offset_in_run, engine::FilePath const* cutout_path, std::uint32_t const* flags,
                                         RefObjectList* list, std::int32_t tunnel_index, double run_length, TunnelType type) {
    auto step = job_state->begin_progress_step(2);
    step.set(1, nullptr);
    TunnelProfile const start_profile(job_state, start_path);
    TunnelProfile const middle_profile(job_state, middle_path);
    TunnelProfile const end_profile(job_state, end_path);
    TunnelProfile const cutout_profile(job_state, cutout_path);
    engine::FilePath directory;
    middle_path->get_directory(directory);
    auto const flag_bits = *flags;
    auto const track_length = track->trace_length(TrackTrace::center);
    if (!(piece_length >= 0x1p-22)) {
        return;
    }
    if (middle_profile.mesh.get() == nullptr) {
        return;
    }
    auto const middle_size = middle_profile.bounds_size();
    auto const cutout_size = cutout_profile.bounds_size();
    if (!(middle_size.x >= MINIMUM_SIZE_SINGLE)) {
        return;
    }
    if (!(middle_size.y >= MINIMUM_SIZE_SINGLE)) {
        return;
    }
    if (!(middle_size.z >= MINIMUM_SIZE_SINGLE)) {
        return;
    }
    auto* const model = new engine::Model();
    engine::IntrusivePointer<engine::Model> model_reference{model};
    model->source_path.assign(directory);
    auto const scale_x = width / middle_size.x;
    auto const scale_y = height / middle_size.y;
    auto const average_scale = (scale_x + scale_y) * 0.5f;
    auto const middle_scale = (flag_bits & 0x100) == 0 ? average_scale : 1.0f;
    auto const scaled_middle_length = static_cast<double>(middle_size.z * middle_scale);
    auto const estimated_count = segment_count(SegmentRounding::nearest, piece_length, scaled_middle_length);
    auto const enlarged_count = estimated_count > 2 ? estimated_count : 2;
    auto const slice_count = (flag_bits & 3) == 3 ? enlarged_count : estimated_count;
    auto const slice_length = static_cast<float>(piece_length / static_cast<double>(static_cast<float>(slice_count)));
    engine::Vector3<float> const middle_scale_vector = {.x = scale_x, .y = scale_y, .z = slice_length / middle_size.z};
    engine::Vector3<float> const middle_translation = {.x = 0.0f, .y = 0.0f, .z = slice_length * -0.5f};
    if (slice_count >= 1) {
        auto const last_slice = slice_count - 1;
        auto const cutout_ratio = slice_length / (average_scale * cutout_size.z);
        auto const rounded_cutout_count = engine::round_to_integer(cutout_ratio);
        auto const cutout_count = rounded_cutout_count > 1 ? rounded_cutout_count : 1;
        auto const cutout_length = slice_length / static_cast<float>(cutout_count);
        auto const cutout_scale_z = static_cast<float>(static_cast<double>(cutout_length / cutout_size.z) * 0x1.0020c49bcp0);
        auto const cutout_translation_z = cutout_length * -0.5f;
        auto const total_distance = static_cast<float>(run_length);
        auto const prepare_vertex = [&](engine::Vertex* vertex, double base_position, engine::Matrix4x3rm<float>& frame) {
            auto const vertex_height = vertex->position.z;
            auto const position =
                advance_track_position(track->is_closed_circuit(), false, track_length, base_position, static_cast<double>(-vertex_height));
            track->single_precision_frame_at_distance(TrackTrace::center, position, true, frame);
            frame.translate_locally(center_x, center_y, 0.0f);
            if ((flag_bits & 0x8) != 0) {
                remove_frame_roll(frame);
            }
            if ((flag_bits & 0x4) != 0) {
                auto const translation = engine::to_translation(frame);
                frame.rows[0][3] = 0;
                frame.rows[1][3] = 0;
                frame.rows[2][3] = 0;
                frame.rotate_locally_around_z(engine::radians(180.0f));
                frame.rows[0][3] = translation.x;
                frame.rows[1][3] = translation.y;
                frame.rows[2][3] = translation.z;
            }
            vertex->position.z = 0;
            return position;
        };
        for (std::int32_t slice_index = 0; slice_index != slice_count; ++slice_index) {
            TunnelProfile current;
            auto const* source = &middle_profile;
            if (slice_index == last_slice && (flag_bits & 0x2) != 0) {
                source = &end_profile;
            }
            if (slice_index == 0 && (flag_bits & 0x1) != 0) {
                source = &start_profile;
            }
            current.assign(source);
            auto const slice_start = segment_boundary_position(slice_index, slice_count, track_length, piece_length, start_position, end_position);
            if (current.mesh.get() == nullptr) {
                continue;
            }
            current.transform(&middle_scale_vector, &middle_translation);
            auto const point_count = current.point_count();
            for (std::int32_t point_index = 0; point_index < point_count; ++point_index) {
                auto* const vertex = current.point_at(point_index);
                engine::Matrix4x3rm<float> frame;
                auto const position = prepare_vertex(vertex, slice_start, frame);
                if ((flag_bits & 0x20) != 0) {
                    float sky_light;
                    track->step_attributes_at_distance(TrackTrace::center, position, nullptr, &sky_light);
                    auto const alpha_value = engine::round_to_integer(sky_light * 255.0f);
                    engine::PackedColor color{.channels = vertex->color};
                    color.set_alpha(static_cast<std::uint8_t>(alpha_value & 0xff));
                    vertex->color = color.channels;
                }
                transform_tunnel_vertex(vertex, &frame);
            }
            current.add_to_model(model);
            if (cutout_profile.mesh.get() == nullptr) {
                continue;
            }
            if (!(cutout_size.x >= MINIMUM_SIZE_SINGLE)) {
                continue;
            }
            if (!(cutout_size.y >= MINIMUM_SIZE_SINGLE)) {
                continue;
            }
            if (!(cutout_size.z >= MINIMUM_SIZE_SINGLE)) {
                continue;
            }
            engine::Vector3<float> const cutout_scale = {.x = scale_x, .y = scale_y, .z = cutout_scale_z};
            engine::Vector3<float> const cutout_translation = {.x = 0.0f, .y = 0.0f, .z = cutout_translation_z};
            auto const base_offset = static_cast<double>(slice_length * static_cast<float>(slice_index)) + offset_in_run;
            for (std::int32_t cutout_index = 0; cutout_index != cutout_count; ++cutout_index) {
                current.assign(&cutout_profile);
                current.transform(&cutout_scale, &cutout_translation);
                auto const cutout_offset = static_cast<double>(cutout_length * static_cast<float>(cutout_index));
                auto const cutout_position = advance_track_position(track->is_closed_circuit(), false, track_length, slice_start, cutout_offset);
                engine::Matrix4x3rm<float> frame;
                auto const start_frame_position =
                    advance_track_position(track->is_closed_circuit(), false, track_length, cutout_position, 0.0);
                track->single_precision_frame_at_distance(TrackTrace::center, start_frame_position, true, frame);
                auto const axis_start = engine::to_translation(frame);
                auto const end_frame_position = advance_track_position(track->is_closed_circuit(), false, track_length, cutout_position,
                                                                       static_cast<double>(cutout_length));
                track->single_precision_frame_at_distance(TrackTrace::center, end_frame_position, true, frame);
                auto const axis_end = engine::to_translation(frame);
                auto const cutout_point_count = current.point_count();
                for (std::int32_t point_index = 0; point_index < cutout_point_count; ++point_index) {
                    auto* const vertex = current.point_at(point_index);
                    engine::Matrix4x3rm<float> vertex_frame;
                    prepare_vertex(vertex, cutout_position, vertex_frame);
                    transform_tunnel_vertex(vertex, &vertex_frame);
                }
                auto const start_distance = static_cast<float>(base_offset + cutout_offset);
                auto const end_distance =
                    static_cast<float>(base_offset + static_cast<double>(cutout_length * static_cast<float>(cutout_index + 1)));
                auto* const intersector =
                    new TunnelConvexIntersector(&current, &cutout_profile, tunnel_index, &axis_start, &axis_end, start_distance, end_distance, total_distance, type);
                engine::IntrusivePointer<TunnelConvexIntersector> intersector_reference(intersector);
                list->append(intersector);
            }
        }
    }
    if ((flag_bits & 0x80) != 0) {
        return;
    }
    model->merge_meshes();
    model->update_material_list();
    auto const weld_tolerance = static_cast<float>(static_cast<double>(slice_length) * 0.001);
    model->for_each_mesh([weld_tolerance](engine::MeshBase& mesh) { weld_nearby_vertices(&mesh, weld_tolerance); });
    FinalRenderModelFlags model_flags = {};
    create_final_render_objects_from_model(job_state, table, model,
                                           const_cast<CoasterStyleSettings*>(settings), &model_flags, nullptr);
    apply_box_texture_mapping(model, {});
    auto* const render_object = new TunnelRenderObject();
    engine::IntrusivePointer<TunnelRenderObject> render_object_reference(render_object);
    engine::GameObject* const game_object = render_object;
    game_object->set_render_layers(0x2000);
    step.set(1, nullptr);
    engine::ShaderFlag construction_flags{};
    std::int32_t const mirrored = 0;
    render_object->construct_from_model(job_state, &construction_flags, &mirrored, model, nullptr);
    render_object->build_occluder_meshes(model);
    append_to_render_entities(render_entities, game_object);
}
}
