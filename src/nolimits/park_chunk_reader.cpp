#include "nolimits/park_chunk_reader.hpp"

#include "engine/allege.hpp"
#include "engine/chunked_file_error.hpp"
#include "engine/file_path.hpp"
#include "engine/job_messages.hpp"
#include "engine/log_function.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/no_limits2_additional1_scenery_info_chunk.hpp"
#include "nolimits/no_limits2_additional2_scenery_info_chunk.hpp"
#include "nolimits/no_limits2_base_transfer_track_chunk.hpp"
#include "nolimits/no_limits2_beam_chunk.hpp"
#include "nolimits/no_limits2_car_chunk.hpp"
#include "nolimits/no_limits2_coaster_extra_data_chunk.hpp"
#include "nolimits/no_limits2_custom_friction_chunk.hpp"
#include "nolimits/no_limits2_file_scripts_chunk.hpp"
#include "nolimits/no_limits2_footer_nodes_chunk.hpp"
#include "nolimits/no_limits2_four_d_parameter_point_chunk.hpp"
#include "nolimits/no_limits2_free_nodes_chunk.hpp"
#include "nolimits/no_limits2_info_chunk.hpp"
#include "nolimits/no_limits2_park_file.hpp"
#include "nolimits/no_limits2_path_chunk.hpp"
#include "nolimits/no_limits2_path_string_table_chunk.hpp"
#include "nolimits/no_limits2_roll_point_chunk.hpp"
#include "nolimits/no_limits2_scenery_instance_script_param_chunk.hpp"
#include "nolimits/no_limits2_script_chunk.hpp"
#include "nolimits/no_limits2_section_chunk.hpp"
#include "nolimits/no_limits2_segment_chunk.hpp"
#include "nolimits/no_limits2_separator_point_chunk.hpp"
#include "nolimits/no_limits2_style_option_chunk.hpp"
#include "nolimits/no_limits2_support_rail_node_point_chunk.hpp"
#include "nolimits/no_limits2_supports_prefab_table_chunk.hpp"
#include "nolimits/no_limits2_switch_track_chunk.hpp"
#include "nolimits/no_limits2_overlay_chunk.hpp"
#include "nolimits/no_limits2_terrain_chunk.hpp"
#include "nolimits/no_limits2_terrain_extra_layer_data.hpp"
#include "nolimits/no_limits2_terrain_user_layer_data.hpp"
#include "nolimits/no_limits2_tilt_track_chunk.hpp"
#include "nolimits/no_limits2_track_trigger_point_chunk.hpp"
#include "nolimits/no_limits2_train_chunk.hpp"
#include "nolimits/no_limits2_transfer_table_chunk.hpp"
#include "nolimits/no_limits2_used_packs_chunk.hpp"
#include "nolimits/no_limits2_user_texture_scenery_info_chunk.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/park_read_access.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_data.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_arguments.hpp"
#include "nolimits/script_parameter_value.hpp"
#include "nolimits/script_value_storage.hpp"
#include "nolimits/section.hpp"
#include "nolimits/section_separator_point.hpp"
#include "nolimits/segment_separator_point.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/terrain_layer_values.hpp"
#include "nolimits/terrain_vertex.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_point.hpp"
#include "nolimits/track_vertex.hpp"
#include "nolimits/transfer_table_special_track.hpp"
#include "nolimits/water_texture_settings.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
void ParkChunkReader::finish_park() {
    std::vector<std::uint32_t> station_values;
    std::vector<std::int32_t> station_indices;
    for (auto const& coaster : park.coasters) {
        std::uint32_t const changes = static_cast<std::uint32_t>(-1);
        coaster->add_changes(changes);
    }
    auto const state_changed = park.rebuild(nullptr);
    if (state_changed) {
        if (!park.changes_enabled) {
            park.changes_pending = true;
        } else {
            park.changes_pending = false;
            park.notify(0);
        }
    } else if (park.changes_enabled && park.changes_pending) {
        park.changes_pending = false;
        park.notify(0);
    }
    for (auto const& coaster : park.coasters) {
        for (std::size_t track_index = 0; track_index < coaster->tracks.size(); ++track_index) {
            auto* const segmentation = coaster->track_at(static_cast<std::uint32_t>(track_index)).segmentation();
            for (auto* const section : segmentation->sections) {
                auto const station_value = section->settings.station_id;
                if (station_value == 0) {
                    continue;
                }
                if (std::find(station_values.begin(), station_values.end(), station_value) == station_values.end()) {
                    station_values.push_back(station_value);
                    station_indices.push_back(section->station_id.value);
                }
                section->settings.station_id = 0;
            }
        }
    }
    for (auto const& coaster : park.coasters) {
        for (std::size_t track_index = 0; track_index < coaster->tracks.size(); ++track_index) {
            auto* const segmentation = coaster->track_at(static_cast<std::uint32_t>(track_index)).segmentation();
            for (auto* const section : segmentation->sections) {
                if (section->settings.synchronized_stations.size() == 0) {
                    continue;
                }
                auto settings = section->settings;
                auto& list = settings.synchronized_stations;
                if (section->settings.type == SectionType::station) {
                    for (auto position = list.size(); position != 0; --position) {
                        auto const entry = list[position - 1];
                        auto const found = std::find(station_values.begin(), station_values.end(), entry);
                        if (found == station_values.end()) {
                            list.erase(list.begin() + static_cast<std::ptrdiff_t>(position - 1));
                            continue;
                        }
                        auto const mapped_index = static_cast<std::size_t>(found - station_values.begin());
                        ASSERT_VECTOR_INDEX(mapped_index, station_indices.size());
                        list[position - 1] = static_cast<std::uint32_t>(station_indices[mapped_index]);
                    }
                } else {
                    list.clear();
                }
                section->apply_settings(settings);
            }
        }
    }
}

namespace {
constexpr VersionNumber LEGACY_STYLE_THRESHOLD{.major_version = 2, .minor_version = 0, .revision = 7, .build = 6};

constexpr std::uint32_t maximum_footer_base_type = 4;

constexpr std::uint32_t maximum_footer_connection_type = 3;

constexpr float MINIMUM_BEAM_EXTENT = 0.01f;

constexpr float MINIMUM_OFFSET = -2.0f;

constexpr float MAXIMUM_OFFSET = 2.0f;

float clamped_offset(float value) {
    auto const upper = value < MAXIMUM_OFFSET ? value : MAXIMUM_OFFSET;
    return value > MINIMUM_OFFSET ? upper : MINIMUM_OFFSET;
}

float clamped_extent(float value) {
    return value > MINIMUM_BEAM_EXTENT ? std::fmin(value, 2.0f) : MINIMUM_BEAM_EXTENT;
}
}

void ParkChunkReader::read_scripts(NLCoaster& coaster, NoLimits2CoasterChunk& chunk, ScriptCollection& scripts) {
    if (auto* const file_scripts = owned_chunk<NoLimits2FileScriptsChunk>(chunk.file_scripts); file_scripts != nullptr) {
        auto const& paths = file_scripts->scripts;
        scripts.script_files.resize(paths.size());
        for (std::size_t index = 0; index < paths.size(); ++index) {
            directory.resolve_relative(paths[index], scripts.script_files[index]);
        }
    }
    for (auto const& script_chunk : chunk.scripts) {
        auto const& script = as_chunk<NoLimits2ScriptChunk>(script_chunk).script;
        scripts.scripts.push_back(script);
        auto& element = scripts.scripts.back();
        if (!script.class_path.text.empty()) {
            directory.resolve_relative(script.class_path, element.class_path);
        } else {
            element.class_path.assign(directory);
        }
        directory.resolve_relative(script.preview_path, element.preview_path);
        for (auto& parameter : element.resources) {
            directory.resolve_relative(parameter.second, parameter.second);
        }
    }
    coaster.set_scripts(scripts);
}

void ParkChunkReader::read_supports(NLCoaster& coaster, NoLimits2SupportsChunk& supports_chunk) {
    auto& supports = *coaster.supports;
    if (auto* const free_nodes = owned_chunk<NoLimits2FreeNodesChunk>(supports_chunk.free_nodes); free_nodes != nullptr) {
        for (auto const& node : free_nodes->nodes) {
            auto const flags = static_cast<SupportFlag>(node.flags);
            supports.add_free_support_node(node.position, &flags);
        }
    }
    if (auto* const footer_nodes = owned_chunk<NoLimits2FooterNodesChunk>(supports_chunk.footer_nodes); footer_nodes != nullptr) {
        for (auto const& node : footer_nodes->nodes) {
            auto const base_type = node.base_type < maximum_footer_base_type ? node.base_type : 0;
            auto const connection_type = node.connection_type < maximum_footer_connection_type ? node.connection_type : 0;
            auto const flags = static_cast<SupportFlag>(node.flags);
            supports.add_footer_support_node(&node.position, static_cast<FooterType>(base_type), static_cast<FooterConnectionStyle>(connection_type),
                                             node.rotation, node.height_offset, node.color.channels, &flags);
        }
    }
    auto* const beams_chunk = owned_chunk<NoLimits2BeamChunk>(supports_chunk.beams);
    if (beams_chunk == nullptr) {
        return;
    }
    for (auto const& beam : beams_chunk->beams) {
        auto type = static_cast<BeamType>(beam.beam_type & 0xff);
        float first_extent = 0.0f;
        float second_extent = 0.0f;
        switch (type) {
        case BeamType::l_beam:
        case BeamType::i_beam:
        case BeamType::box_beam:
        case BeamType::wooden_beam:
        case BeamType::wooden_catwalk:
        case BeamType::c_beam:
        case BeamType::steel_spine:
        case BeamType::rounded_hollow_beam:
        case BeamType::hollow_beam:
            first_extent = clamped_extent(beam.size.x);
            second_extent = clamped_extent(beam.size.y);
            break;
        case BeamType::pipe:
        case BeamType::steel_cable:
            first_extent = clamped_extent(beam.size.x);
            break;
        case BeamType::looping_box_beam:
            break;
        default:
            type = BeamType::none;
            break;
        }
        auto const flags = static_cast<SupportFlag>(beam.flags);
        auto const beam_index = supports.add_support_beam(true, &beam.start, &beam.end, true, type, &flags,
                                                          beam.color.channels, first_extent, second_extent, beam.roll);
        if (beam_index == -1) {
            engine::add_job_warning_formatted(job, "%s",
                                            "Cannot add support beam, because of a node compatibility problem. Maybe this file was saved with a newer "
                                            "version?");
            engine::log_notice("BBB: %d(%d(%d)) %d(%d(%d))\n", beam.start.type, beam.start.parameters[0], beam.start.parameters[1], beam.end.type,
                             beam.end.parameters[0], beam.end.parameters[1]);
            return;
        }
        auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(beam_index));
        ASSERT_VECTOR_INDEX(position, supports.beams.size());
        auto& beam_object = *supports.beams[position];
        beam_object.flags = static_cast<SupportFlag>(beam.flags);
        for (auto const& marker : beam.markers) {
            beam_object.add_beam_node(marker.position, marker.type);
        }
        beam_object.set_offsets(clamped_offset(beam.offset_x), 0.0f, clamped_offset(beam.start_height_offset), clamped_offset(beam.end_height_offset));
        beam_object.start_extension = clamped_offset(beam.start_extension);
        beam_object.end_extension = clamped_offset(beam.end_extension);
    }
}

void ParkChunkReader::read_style_options(NLCoaster& coaster, NoLimits2CoasterChunk& chunk, CoasterStyle& style) {
    std::vector<std::string> names;
    for (auto const& option_chunk : chunk.style_options) {
        auto const& name = as_chunk<NoLimits2StyleOptionChunk>(option_chunk).option;
        if (std::find(names.begin(), names.end(), name) != names.end()) {
            continue;
        }
        if (!style.is_style_option_valid(name.c_str())) {
            continue;
        }
        names.push_back(name);
    }
    assign_coaster_style_option_names(coaster.style_option_names, names.data(), names.data() + names.size());
}

void ParkChunkReader::upgrade_legacy_style_settings(NLCoaster& coaster, CoasterStyle& style) {
    if (style.style_id != CoasterStyleId::band_m_dive) {
        return;
    }
    if (!LEGACY_STYLE_THRESHOLD.is_newer_than(info_version)) {
        return;
    }
    CoasterStyleSettings settings = coaster.style_settings;
    settings.chassis_color = settings.car_color;
    coaster.set_style_settings(settings);
}

namespace {
constexpr std::uint8_t maximum_operating_mode = 2;

constexpr auto maximum_friction_model_type = static_cast<std::uint8_t>(FrictionModelType::standard_air_drag);

constexpr auto MAXIMUM_HEARTLINE_SOURCE = static_cast<std::uint8_t>(HeartlineOffsetSource::custom);

constexpr std::uint32_t MAXIMUM_TRAINS = 0x20;

constexpr std::uint32_t MAXIMUM_CARS = 0x20;

constexpr std::uint8_t LAST_TRAIN_INDEX = 0x1f;
}

std::uint8_t ParkChunkReader::clamped_to_limit(std::uint8_t value, std::uint8_t maximum) {
    return value > maximum ? 0 : value;
}

engine::ErrorObjectReference ParkChunkReader::read_coasters() {
    step.set(2, "Creating Coasters");
    auto const count = park_file.coasters.size();
    for (std::size_t index = 0; index < count; ++index) {
        if (auto error = read_coaster(index, count); error != nullptr) {
            return error;
        }
    }
    for (auto const& coaster : park.coasters) {
        coaster->finish();
    }
    return {};
}

void ParkChunkReader::apply_coaster_settings(NLCoaster& coaster, NoLimits2CoasterChunk& chunk) {
    coaster.set_name(chunk.name);
    coaster.set_style_name(chunk.style);
    CoasterStyleSettings settings = chunk.style_settings;
    if (auto* const extra = owned_chunk<NoLimits2CoasterExtraDataChunk>(chunk.extra_data); extra != nullptr) {
        settings.nylon_color = extra->nylon_color.channels;
        settings.floor_color = extra->floor_color.channels;
        settings.second_wheel_color = extra->has_second_wheel_color ? extra->second_wheel_color.channels : extra->nylon_color.channels;
        if (extra->has_second_accent_color) {
            settings.second_accent_color = extra->second_accent_color.channels;
        } else {
            settings.second_accent_color = settings.accent_color;
        }
        coaster.four_dimensional_center = static_cast<double>(extra->four_dimensional_center);
        coaster.default_four_dimensional_parameter = static_cast<double>(extra->default_four_dimensional_parameter);
        coaster.mute_trains_roll = extra->mute_trains_roll;
        coaster.harness_sound = extra->harness_sound;
    }
    coaster.set_style_settings(settings);
    coaster.apply_style(job, 0, static_cast<CoasterStyleId>(chunk.style_id));
}

engine::ErrorObjectReference ParkChunkReader::read_coaster(std::size_t index, std::size_t count) {
    auto coaster_step = job.begin_progress_step(count);
    coaster_step.set(1, nullptr);
    auto& chunk = as_chunk<NoLimits2CoasterChunk>(park_file.coasters[index]);
    engine::IntrusivePointer<NLCoaster> const created(new NLCoaster);
    auto& coaster = *created;
    apply_coaster_settings(coaster, chunk);
    auto* const style = coaster.style.get();
    TrackStyle const* const style_remap_table = style != nullptr ? style->track_style.get() : nullptr;
    coaster.set_operating_mode(static_cast<OperatingMode>(clamped_to_limit(chunk.operating_mode, maximum_operating_mode)));
    coaster.set_friction_model_type(static_cast<FrictionModelType>(std::min(chunk.friction_model_type, maximum_friction_model_type)));
    coaster.set_heartline_offset_source(static_cast<HeartlineOffsetSource>(clamped_to_limit(chunk.heartline_offset_source, MAXIMUM_HEARTLINE_SOURCE)));
    coaster.set_custom_heartline_offset({chunk.custom_heartline_offset.x, chunk.custom_heartline_offset.y});
    if (auto* const friction = owned_chunk<NoLimits2CustomFrictionChunk>(chunk.custom_friction); friction != nullptr) {
        coaster.set_custom_friction(friction->constant, friction->quadratic);
    }
    read_custom_tracks(coaster, chunk, style_remap_table);
    if (auto error = read_special_tracks(coaster, chunk, style_remap_table); error != nullptr) {
        return error;
    }
    read_trains(coaster, chunk);
    ScriptCollection scripts;
    read_scripts(coaster, chunk, scripts);
    if (auto* const supports_chunk = owned_chunk<NoLimits2SupportsChunk>(chunk.supports); supports_chunk != nullptr) {
        read_supports(coaster, *supports_chunk);
    }
    if (style != nullptr) {
        read_style_options(coaster, chunk, *style);
        upgrade_legacy_style_settings(coaster, *style);
    }
    coaster_style_replaced |= static_cast<CoasterStyleId>(chunk.style_id) == CoasterStyleId::vekoma_mk1101_v2 ? 1 : 0;
    return {};
}

void ParkChunkReader::read_trains(NLCoaster& coaster, NoLimits2CoasterChunk& chunk) {
    {
        auto const setup = std::make_unique<TrainSetup>();
        fill_train_setup(setup.get(), chunk);
        coaster.set_train_setup(*setup, true);
    }
    park.insert_coaster(static_cast<std::int32_t>(park.coasters.size()), &coaster);
    coaster.freeze_after_load = chunk.frozen;
    coaster.set_hide_wireframe(chunk.hide_wireframe);
}

void ParkChunkReader::fill_train_setup(TrainSetup* setup, NoLimits2CoasterChunk& chunk) {
    if (chunk.trains.size() >= std::size_t(INT32_MAX)) {
        engine::throw_runtime_exception("Too many train chunks");
    }
    setup->train_count = 0;
    auto const requested = std::min(static_cast<std::int32_t>(chunk.cars_per_train), static_cast<std::int32_t>(MAXIMUM_TRAINS));
    setup->cars_per_train = static_cast<std::uint8_t>(requested > 1 ? requested : 1);
    for (auto const& train_chunk : chunk.trains) {
        auto& train = as_chunk<NoLimits2TrainChunk>(train_chunk);
        auto const car_count = train.car_count;
        if (car_count - 1 > MAXIMUM_TRAINS - 1) {
            continue;
        }
        auto const train_index = setup->train_count;
        if (train_index > LAST_TRAIN_INDEX) {
            continue;
        }
        if (train_index == 0) {
            setup->cars_per_train = static_cast<std::uint8_t>(car_count);
            if (static_cast<std::uint32_t>(setup->cars_per_train) != car_count) {
                continue;
            }
        } else if (car_count != setup->cars_per_train) {
            continue;
        }
        auto& slot = setup->trains[train_index];
        slot.name = train.name;
        slot.backwards = train.backwards;
        slot.removed_from_track = train.removed;
        if (auto* const car_setup = owned_chunk<NoLimits2IndividualCarSetupChunk>(train.individual_car_setup); car_setup != nullptr) {
            car_setup->apply_extended();
            slot.train_setup.assign_from_chunk(*car_setup);
            for (auto& entry : slot.train_setup.entries) {
                directory.resolve_relative(entry.path, entry.path);
            }
        }
        for (auto const& car_chunk : train.car_chunks) {
            auto& car = as_chunk<NoLimits2CarChunk>(car_chunk);
            if (car.car_index > MAXIMUM_CARS) {
                continue;
            }
            auto* const car_setup = owned_chunk<NoLimits2IndividualCarSetupChunk>(car.individual_car_setup);
            if (car_setup == nullptr) {
                continue;
            }
            auto& target = slot.cars[car.car_index];
            car_setup->apply_extended();
            target.assign_from_chunk(*car_setup);
            for (auto& entry : target.entries) {
                directory.resolve_relative(entry.path, entry.path);
            }
        }
        setup->train_count = static_cast<std::uint8_t>(std::min(setup->train_count, LAST_TRAIN_INDEX) + 1);
    }
}

namespace {
constexpr std::uint32_t special_prefab_type = 1;

constexpr std::uint32_t second_prefab_type = 2;

constexpr std::uint32_t last_prefab_type = 0x10f;

constexpr std::uint32_t PREFAB_RANGE_SIZE = 10;
}

void ParkChunkReader::read_custom_tracks(NLCoaster& coaster, NoLimits2CoasterChunk& chunk, TrackStyle const* style_remap_table) {
    ASSERT(chunk.custom_tracks.size() < std::size_t(INT32_MAX));

    for (auto const& track_chunk : chunk.custom_tracks) {
        read_custom_track(coaster, chunk, as_chunk<NoLimits2CustomTrackChunk>(track_chunk), style_remap_table);
    }
}

void ParkChunkReader::read_custom_track(NLCoaster& coaster, NoLimits2CoasterChunk& chunk, NoLimits2CustomTrackChunk& track_chunk, TrackStyle const* style_remap_table) {
    auto const existing_count = coaster.custom_tracks.size();
    coaster.add_custom_track(static_cast<std::int32_t>(existing_count));
    auto& track = *coaster.custom_track_at(static_cast<std::int32_t>(existing_count));
    track.start_roll_point->angle_in_degrees = track_chunk.start_roll_angle_in_degrees;
    track.start_roll_point->vertical = track_chunk.start_roll_vertical;
    track.end_roll_point->angle_in_degrees = track_chunk.end_roll_angle_in_degrees;
    track.end_roll_point->vertical = track_chunk.end_roll_vertical;
    auto& part = track.segment_section_part();
    if (auto* const segment = owned_chunk<NoLimits2SegmentChunk>(track_chunk.segment); segment != nullptr) {
        if (style_remap_table != nullptr) {
            style_remap_table->convert_segment_style(&segment->settings.style_slot, info_version);
        }
        part.segment.settings = segment->settings;
    }
    if (auto* const section = owned_chunk<NoLimits2SectionChunk>(track_chunk.section); section != nullptr) {
        part.section.apply_settings(section->settings);
    }
    auto const vertex_count = track_chunk.vertices.size();
    ASSERT(vertex_count < maximum_element_count);
    for (std::size_t vertex_index = 0; vertex_index < vertex_count; ++vertex_index) {
        auto const* const source = track_chunk.vertices.data() + vertex_index;
        track.add_vertex(static_cast<std::int32_t>(vertex_index), {.x = source->position.x, .y = source->position.y, .z = source->position.z}, false,
                         1.0);
        auto* const vertex = track.vertex(static_cast<std::int32_t>(vertex_index));
        vertex->weight = source->position.w;
        vertex->locked = source->locked;
        vertex->strict = source->strict;
    }
    if (track_chunk.closed_circuit) {
        track.close(true);
    }
    for (auto const& roll_chunk : track_chunk.roll_point_chunks) {
        auto& roll = as_chunk<NoLimits2RollPointChunk>(roll_chunk);
        engine::IntrusivePointer<RollPoint> const point{new RollPoint(roll.position, roll.angle_in_degrees, roll.vertical, roll.strict)};
        track.add_track_point(point.get());
    }
    read_separator_points(track, track_chunk, style_remap_table);
    for (auto const& parameter_chunk : track_chunk.four_d_parameter_chunks) {
        auto& parameter = as_chunk<NoLimits2FourDParameterPointChunk>(parameter_chunk);
        engine::IntrusivePointer<NL4DParameterPoint> const point{new NL4DParameterPoint(parameter.position, parameter.parameter)};
        track.add_track_point(point.get());
    }
    for (auto const& trigger_chunk : track_chunk.track_trigger_chunks) {
        auto& trigger = as_chunk<NoLimits2TrackTriggerPointChunk>(trigger_chunk);
        auto type = TriggerType::none;
        if (trigger.trigger_type <= static_cast<std::uint32_t>(TriggerType::reset_time_comb)) {
            type = static_cast<TriggerType>(trigger.trigger_type);
        }
        engine::IntrusivePointer<TrackTriggerPoint> const point{new TrackTriggerPoint(trigger.position, type)};
        point->trigger->name() = trigger.name;
        track.add_track_point(point.get());
    }
    read_support_rail_nodes(track, chunk, track_chunk);
}

void ParkChunkReader::read_separator_points(CustomTrack& track, NoLimits2CustomTrackChunk& track_chunk, TrackStyle const* style_remap_table) {
    for (auto const& separator_chunk : track_chunk.separator_chunks) {
        auto& separator = as_chunk<NoLimits2SeparatorPointChunk>(separator_chunk);
        auto* const segment = owned_chunk<NoLimits2SegmentChunk>(separator.segment);
        if (segment != nullptr && style_remap_table != nullptr) {
            style_remap_table->convert_segment_style(&segment->settings.style_slot, info_version);
        }
        auto* const section = owned_chunk<NoLimits2SectionChunk>(separator.section);
        if (section == nullptr) {
            engine::IntrusivePointer<SegmentSeparatorPoint> const point{new SegmentSeparatorPoint(separator.position)};
            if (segment != nullptr) {
                point->segment.settings = segment->settings;
            }
            track.add_track_point(point.get());
            continue;
        }
        std::string const empty_name;
        engine::IntrusivePointer<SectionSeparatorPoint> const point{new SectionSeparatorPoint(separator.position, empty_name)};
        if (segment != nullptr) {
            point->segment.settings = segment->settings;
        }
        point->section.apply_settings(section->settings);
        track.add_track_point(point.get());
    }
}

void ParkChunkReader::read_support_rail_nodes(CustomTrack& track, NoLimits2CoasterChunk& chunk, NoLimits2CustomTrackChunk& track_chunk) {
    auto const& nodes = track_chunk.support_rail_node_chunks;
    ASSERT(nodes.size() < std::size_t(INT32_MAX));

    for (auto const& node_chunk : nodes) {
        auto& rail_node = as_chunk<NoLimits2SupportRailNodePointChunk>(node_chunk);
        engine::FilePath prefab_path;
        auto prefab_type = rail_node.prefab_type;
        if (prefab_type - 0x100 >= PREFAB_RANGE_SIZE) {
            if (prefab_type == special_prefab_type) {
                auto* const supports_chunk = owned_chunk<NoLimits2SupportsChunk>(chunk.supports);
                if (supports_chunk != nullptr) {
                    if (auto* const table = owned_chunk<NoLimits2SupportsPrefabTableChunk>(supports_chunk->prefab_table); table != nullptr) {
                        auto const index = static_cast<std::uint32_t>(rail_node.one_based_prefab_index - 1);
                        if (table->prefabs.size() > index) {
                            prefab_path.assign(table->prefabs[index]);
                        }
                    }
                }
                if (prefab_path.text.empty()) {
                    continue;
                }
            } else {
                auto const normalized = prefab_type == second_prefab_type ? prefab_type : 0;
                prefab_type = prefab_type == last_prefab_type ? prefab_type : normalized;
            }
        }
        PrefabNodeData data;
        data.kind = prefab_type;
        data.size = rail_node.size;
        data.path.assign(prefab_path);
        auto const prefab_flags = static_cast<SupportFlag>(rail_node.flags);
        auto const properties = support_prefab_properties(&prefab_flags);
        auto prefab = std::make_unique<SupportRailConnector>(&data, properties, rail_node.color.channels, has_flag(prefab_flags, SupportFlag::dims_tunnel));
        if (has_flag(prefab_flags, SupportFlag::generated)) {
            prefab->flags |= SupportFlag::generated;
        }
        if (prefab_type == special_prefab_type) {
            prefab->parameters = rail_node.prefab_parameters;
        }
        {
            engine::IntrusivePointer<SupportTrackPoint> const point{new SupportTrackPoint(rail_node.position, std::move(prefab))};
            track.add_track_point(point.get());
        }
    }
}

namespace {
constexpr VersionNumber FIRST_LEGACY_THRESHOLD{.major_version = 2, .minor_version = 2, .revision = 3, .build = 6};

constexpr VersionNumber SECOND_LEGACY_THRESHOLD{.major_version = 2, .minor_version = 5, .revision = 5, .build = 0};

std::uint8_t clamped_date_part(std::uint32_t value, std::int32_t minimum, std::int32_t maximum) {
    return static_cast<std::uint8_t>(std::max(std::min(static_cast<std::int32_t>(value), maximum), minimum));
}
}

ParkChunkReader::ParkChunkReader(Park& reading_park, engine::JobState& reading_job, engine::File* reading_file,
                                 NoLimits2ParkFile& reading_park_file, bool first, bool second, VersionNumber const& version)
    : park(reading_park),
      job(reading_job),
      file(reading_file),
      park_file(reading_park_file),
      coasters_only(first),
      from_package(second),
      current_version(version),
      directory(reading_file->path()),
      info_version{},
      step(reading_job.begin_progress_step(10)) {
    directory.reduce_to_directory();
}

void ParkChunkReader::apply_info(NoLimits2InfoChunk const& info) {
    info_version = info.version;
    if (info_version.is_newer_than(current_version)) {
        auto const saved_text = info_version.text();
        auto const running_text = current_version.text();
        engine::add_job_warning_formatted(job,
                                        "The park file was saved using a newer version (%s).\nThis file might use features or depend on bugfixes not "
                                        "present in the current application version (%s) and might therefore not work correctly!",
                                        saved_text.c_str(), running_text.c_str());
    }
    legacy_park_first_threshold() = FIRST_LEGACY_THRESHOLD.is_newer_than(info_version);
    legacy_park_second_threshold = from_package ? SECOND_LEGACY_THRESHOLD.is_newer_than(info_version) : false;
    park.info_version = info_version;
    park.author = info.author;
    park.description = info.description;
    park.loading_panel_type = info.loading_panel_at_bottom ?LoadingPanelPosition::bottom : LoadingPanelPosition::center;
    directory.resolve_relative(info.preview_image, park.preview_image());
    directory.resolve_relative(info.environment, file_name);
    if (park.environment_path().text != file_name.text) {
        park.environment_path().assign(file_name);
        park.changes |= ParkChange::environment;
    }
    park.selected_coaster_index = info.selected_coaster_index;
    park.date_override_enabled = info.date_override_enabled;
    park.override_date = {clamped_date_part(info.override_month, 1, 12), clamped_date_part(info.override_day, 1, 31),
                          clamped_date_part(info.override_hour, 0, 23), clamped_date_part(info.override_minute, 0, 59)};
    park.initial_position_enabled = info.initial_position_enabled;
    park.initial_position = info.initial_position;
    clamp_to_view_bounds(park.initial_position);
    park.initial_yaw = info.initial_yaw;
    park.initial_pitch = info.initial_pitch;
    park.initial_view = static_cast<InitialView>(info.initial_view);
    park.weather_override_enabled = info.weather_override_enabled;
    park.override_rain = info.override_rain;
    park.override_snow = info.override_snow;
    park.override_fog = info.override_fog;
    park.override_wind = info.override_wind;
    park.override_cloud = info.override_cloud;
    park.override_overcast = info.override_overcast;
    park.override_thunder = info.override_thunder;
    park.demo_compatible = false;
}

void ParkChunkReader::read_info() {
    step.set(1, "Creating Info");
    file->path().get_file_name(file_name.text);
    file_name.remove_extension();
    if (park_file.info != nullptr) {
        apply_info(*static_cast<NoLimits2InfoChunk const*>(park_file.info.get()));
    }
    read_overlays();
    if (park_file.used_packs == nullptr) {
        return;
    }
    auto const* const packs_chunk = static_cast<NoLimits2UsedPacksChunk const*>(park_file.used_packs.get());
    auto const* const source = &packs_chunk->packs;
    if (park.change_list.get() == source) {
        return;
    }
    *park.change_list = *source;
}

void ParkChunkReader::read_overlays() {
    for (auto const& overlay_chunk : park_file.overlays) {
        auto const& source = as_chunk<NoLimits2OverlayChunk>(overlay_chunk);
        if (source.view_index >= park.overlays.size()) {
            continue;
        }
        auto& overlay = park.overlays[source.view_index];
        overlay.center = source.center;
        overlay.size = source.size;
        overlay.rotation = source.rotation;
        overlay.transparency = source.transparency;
        directory.resolve_relative(source.image, overlay.image);
    }
}

namespace {
constexpr std::uint64_t INSTANCE_STEP_COUNT = 100;

constexpr std::uint8_t scene_object_load_flag_shift = 2;

constexpr std::uint8_t scene_object_load_flag_mask = 0x4;

constexpr std::int32_t COLOR_SLOT_COUNT = 8;
}

void ParkChunkReader::read_paths() {
    auto const& paths = park_file.paths;
    if (paths.empty() || park_file.path_string_table == nullptr) {
        return;
    }
    auto& table = as_chunk<NoLimits2PathStringTableChunk>(park_file.path_string_table);
    for (auto const& path_raw : paths) {
        auto& path_chunk = as_chunk<NoLimits2PathChunk>(path_raw);
        auto* const data = path_chunk.data.get();
        if (data == nullptr) {
            continue;
        }
        data->adjust_terrain = false;
        auto const* const path_material = table.path_string_at(path_chunk.path_string_index);
        auto const* const curb_material = table.path_string_at(path_chunk.curb_string_index);
        if (path_material == nullptr || curb_material == nullptr) {
            continue;
        }
        if (!park.paths->add_path(path_material, curb_material, &data->path_material_index, &data->curb_material_index)) {
            continue;
        }
        park.paths->apply_path(&job, data);
    }
    park.changes |= ParkChange::paths;
}

engine::ErrorObjectReference ParkChunkReader::read_scenery() {
    step.set(5, "Loading Scenery");
    if (park_file.scenery == nullptr || coasters_only) {
        return {};
    }
    auto& scenery = as_chunk<NoLimits2SceneryChunk>(park_file.scenery);
    std::vector<std::shared_ptr<NLSceneObject>> scene_objects;
    auto objects_step = job.begin_progress_step(2);
    objects_step.set(1, "Loading Scene Objects");
    auto const object_count = scenery.objects.size();
    scene_objects.reserve(object_count);
    for (std::size_t index = 0; index < object_count; ++index) {
        auto object_step = job.begin_progress_step(object_count);
        object_step.set(1, nullptr);
        auto const& object = scenery.objects[index];
        directory.resolve_relative(object.path, file_name);
        auto& content = job.content();
        auto const previous_flag = content.errors_as_warnings;
        content.errors_as_warnings = true;
        std::int32_t result = 0;
        auto scene_object = park.load_scene_object(job, file_name, 0, nullptr, &result);
        if (scene_object != nullptr) {
            auto const expanded = static_cast<std::uint8_t>(object.expanded);
            scene_object->load_flags =
                static_cast<std::uint8_t>((scene_object->load_flags & ~scene_object_load_flag_mask) | (expanded << scene_object_load_flag_shift));
            scene_objects.push_back(scene_object);
        }
        scene_object.reset();
        content.errors_as_warnings = previous_flag;
    }
    objects_step.set(1, "Load Scene Object Instances");
    return read_scene_object_instances(scenery, scene_objects);
}

engine::ErrorObjectReference ParkChunkReader::read_scene_object_instances(NoLimits2SceneryChunk& scenery,
                                                                        std::vector<std::shared_ptr<NLSceneObject>> const& scene_objects) {
    auto const instance_count = scenery.instances.size();
    park.scene_object_instances.reserve(instance_count);
    for (std::size_t index = 0; index < instance_count; ++index) {
        if (auto error = read_scene_object_instance(scenery, scene_objects, index, instance_count); error != nullptr) {
            return error;
        }
    }
    return {};
}

engine::ErrorObjectReference ParkChunkReader::read_scene_object_instance(NoLimits2SceneryChunk& scenery,
                                                                       std::vector<std::shared_ptr<NLSceneObject>> const& scene_objects,
                                                                       std::size_t index, std::size_t count) {
    auto instance_step = job.begin_progress_step(count);
    instance_step.set(1, nullptr);
    auto const& record = scenery.instances[index];
    if (static_cast<std::int32_t>(record.object_index) < 0 || record.object_index >= scene_objects.size()) {
        return engine::create_chunked_file_invalid_data_error("Invalid scene object instance index");
    }
    auto detail_step = job.begin_progress_step(INSTANCE_STEP_COUNT);
    detail_step.set(99, nullptr);
    NoLimits2Additional1SceneryInfoChunk* first_info = nullptr;
    for (auto const& candidate : scenery.additional1_instance_info_chunks) {
        auto& chunk = as_chunk<NoLimits2Additional1SceneryInfoChunk>(candidate);
        if (static_cast<std::int64_t>(static_cast<std::int32_t>(chunk.instance_index)) == static_cast<std::int64_t>(index)) {
            first_info = &chunk;
            break;
        }
    }
    NoLimits2Additional2SceneryInfoChunk* second_info = nullptr;
    for (auto const& candidate : scenery.additional2_instance_info_chunks) {
        auto& chunk = as_chunk<NoLimits2Additional2SceneryInfoChunk>(candidate);
        if (static_cast<std::int64_t>(static_cast<std::int32_t>(chunk.instance_index)) == static_cast<std::int64_t>(index)) {
            second_info = &chunk;
            break;
        }
    }
    auto* const scene_object = scene_objects[record.object_index].get();
    SceneObjectInstanceArguments arguments;
    arguments.position = record.position;
    if (first_info != nullptr) {
        arguments.reserved_value = static_cast<std::int32_t>(first_info->reserved_value);
    }
    auto reference = scene_object->create_instance(&job, &arguments);
    detail_step.set(1, nullptr);
    auto& instance = *reference;
    auto const previous_flags = instance.flags;
    instance.flags = previous_flags & ~SceneObjectInstanceFlag::placed;
    instance.set_rotation(record.rotation);
    instance.set_scale(record.scale);
    if (record.keep_uniform_scale) {
        instance.set_keep_uniform_scale(true);
    }
    auto const uniform_record_scale = record.scale.x == record.scale.y && record.scale.x == record.scale.z;
    if (has_flag(instance.flags, SceneObjectInstanceFlag::keep_uniform_scale) && !uniform_record_scale) {
        instance.set_keep_uniform_scale(false);
    }
    if ((instance.scene_object->data.flags & 0x2) == 0) {
        instance.set_name(record.name);
    }
    instance.set_dims_in_tunnel(record.dims_tunnel);
    instance.set_locked(record.locked);
    instance.set_placement_mode(record.placement_mode);
    for (std::int32_t slot = 0; slot < COLOR_SLOT_COUNT; ++slot) {
        instance.set_user_color(slot, record.colors_enabled[static_cast<std::size_t>(slot)],
                                record.colors[static_cast<std::size_t>(slot)].channels);
    }
    if (second_info != nullptr) {
        for (std::int32_t slot = 0; slot < COLOR_SLOT_COUNT; ++slot) {
            instance.set_user_color(COLOR_SLOT_COUNT + slot, second_info->colors_enabled[static_cast<std::size_t>(slot)],
                                    second_info->colors[static_cast<std::size_t>(slot)].channels);
        }
    }
    if (!scenery.script_parameter_chunks.empty()) {
        read_instance_script_parameters(scenery, instance, *scene_object, index);
        instance.finish_script_parameters();
    }
    if (first_info != nullptr) {
        instance.set_hidden(first_info->hidden);
    }
    if (!scenery.user_texture_instance_info_chunks.empty() && scene_object != nullptr) {
        auto const& slots = scene_object->data.user_texture_slots;
        auto const slot_count = static_cast<std::ptrdiff_t>(slots.size());
        for (auto const& candidate : scenery.user_texture_instance_info_chunks) {
            auto& chunk = as_chunk<NoLimits2UserTextureSceneryInfoChunk>(candidate);
            if (static_cast<std::int64_t>(static_cast<std::int32_t>(chunk.instance_index)) != static_cast<std::int64_t>(index)) {
                continue;
            }
            auto const slot = static_cast<std::int32_t>(chunk.texture_slot);
            if (slot < 0 || slot_count <= slot) {
                continue;
            }
            engine::FilePath texture;
            directory.resolve_relative(chunk.texture, texture);
            instance.set_user_texture(slot, &texture);
        }
    }
    instance.flags = with_flag(instance.flags, SceneObjectInstanceFlag::placed, has_flag(previous_flags, SceneObjectInstanceFlag::placed));
    auto* const inserted = &instance;
    park.scene_object_instances.push_back(reference);
    if (park.scene_attached) {
        inserted->add_to_scene();
    }
    inserted->flags |= SceneObjectInstanceFlag::pending;
    park.changes |= ParkChange::scene_object_instances;
    instance.update_transform(&job);
    return {};
}

void ParkChunkReader::read_instance_script_parameters(NoLimits2SceneryChunk& scenery, SceneObjectInstance& instance, NLSceneObject& scene_object,
                                                      std::size_t index) {
    for (auto const& candidate : scenery.script_parameter_chunks) {
        auto& chunk = as_chunk<NoLimits2SceneryInstanceScriptParamChunk>(candidate);
        if (static_cast<std::int64_t>(static_cast<std::int32_t>(chunk.type)) != static_cast<std::int64_t>(index)) {
            continue;
        }
        ScriptValueStorage parameter;
        auto* const value = parameter.get();
        value->bool_value = chunk.bool_value;
        value->integer_value = static_cast<std::int32_t>(chunk.integer_value);
        value->double_value = chunk.double_value;
        value->string_value = chunk.string_value;
        directory.resolve_relative(chunk.path_value, value->path_value);
        if ((scene_object.load_flags & 0x8) != 0) {
            auto const* const found = scene_object.data.scripts.find_parameter(&chunk.name);
            if (found == nullptr) {
                continue;
            }
            ScriptValueStorage definition{found};
            if (!script_parameter_values_differ(value, definition.get())) {
                continue;
            }
        }
        instance.set_script_parameter(&chunk.name, value);
    }
}

engine::ErrorObjectReference ParkChunkReader::read_special_tracks(NLCoaster& coaster, NoLimits2CoasterChunk& chunk, TrackStyle const* style_remap_table) {
    ASSERT(chunk.special_tracks.size() < std::size_t(INT32_MAX));

    for (auto const& special_chunk : chunk.special_tracks) {
        auto& track_chunk = as_chunk<NoLimits2SpecialTrackChunk>(special_chunk);
        if (!coaster.add_special_track(static_cast<SpecialTrackType>(track_chunk.special_track_type))) {
            engine::add_job_warning_formatted(job,
                                            "A coaster contains an unknown special track element\nThis park might require a newer application version to "
                                            "work correctly!");
            continue;
        }
        auto const special_count = coaster.special_tracks.size();
        auto const last_index = static_cast<std::int64_t>(static_cast<std::int32_t>(special_count)) - 1;
        ASSERT_VECTOR_INDEX(static_cast<std::size_t>(last_index), special_count);
        auto* const special_track = coaster.special_tracks[static_cast<std::size_t>(last_index)].get();
        if (special_track == nullptr) {
            continue;
        }
        special_track->set_name(track_chunk.name);
        special_track->set_placement(track_chunk.placement_position, track_chunk.placement_rotation);
        auto const socket_count = track_chunk.socket_connections.size();
        ASSERT(socket_count < std::size_t(INT32_MAX));

        auto const plug_count = track_chunk.plug_connections.size();
        ASSERT(plug_count < std::size_t(INT32_MAX));

        if (!special_track->resize_connections(socket_count, plug_count)) {
            return engine::create_chunked_file_invalid_data_error("SpecialTrack: invalid socket or plug count");
        }
        if (track_chunk.switch_time != 0.0f) {
            special_track->set_switch_time(track_chunk.switch_time);
        }
        special_track->locked = track_chunk.locked;
        if (auto error = read_special_track_connections(coaster, *special_track, track_chunk); error != nullptr) {
            return error;
        }
        read_special_track_devices(*special_track, track_chunk);
        read_special_track_branches(*special_track, track_chunk, style_remap_table);
    }
    return {};
}

engine::ErrorObjectReference ParkChunkReader::read_special_track_connections(NLCoaster& coaster, NLSpecialTrack& special_track,
                                                                           NoLimits2SpecialTrackChunk& track_chunk) {
    auto const& sockets = track_chunk.socket_connections;
    auto const socket_count = static_cast<std::uint32_t>(sockets.size());
    auto const custom_track_count = static_cast<std::int32_t>(coaster.custom_tracks.size());
    for (std::uint32_t socket_index = 0; static_cast<std::int32_t>(socket_count) >= 1 && socket_index < socket_count; ++socket_index) {
        auto const value = static_cast<std::int32_t>(sockets[socket_index]);
        if (value == 0) {
            continue;
        }
        if (value < 1 || value > custom_track_count) {
            return engine::create_chunked_file_invalid_data_error("Invalid track index");
        }
        auto* const custom_track = coaster.custom_track_at(value - 1);
        if (custom_track->next_special_track != nullptr || custom_track->next_connection_index != -1) {
            return engine::create_chunked_file_invalid_data_error("Invalid connection");
        }
        auto const previous_count = static_cast<std::int32_t>(static_cast<std::uint32_t>(special_track.previous_connections.size()));
        if (static_cast<std::int32_t>(socket_index) >= previous_count) {
            return engine::create_chunked_file_invalid_data_error("Invalid socket index");
        }
        custom_track->set_next_special_track(&special_track, static_cast<std::int32_t>(socket_index));
        special_track.connect_previous(static_cast<std::int32_t>(socket_index), custom_track);
    }
    auto const& plugs = track_chunk.plug_connections;
    ASSERT(plugs.size() < std::size_t(INT32_MAX));

    for (std::size_t plug_index = 0; plug_index < plugs.size(); ++plug_index) {
        auto const value = static_cast<std::int32_t>(plugs[plug_index]);
        if (value == 0) {
            continue;
        }
        if (value < 1 || value > custom_track_count) {
            return engine::create_chunked_file_invalid_data_error("invalid track index");
        }
        auto* const custom_track = coaster.custom_track_at(value - 1);
        if (custom_track->previous_special_track != nullptr || custom_track->previous_connection_index != -1) {
            return engine::create_chunked_file_invalid_data_error("invalid connection");
        }
        auto const next_count = static_cast<std::int32_t>(static_cast<std::uint32_t>(special_track.next_connections.size()));
        if (static_cast<std::int64_t>(plug_index) >= next_count) {
            return engine::create_chunked_file_invalid_data_error("invalid plug index");
        }
        custom_track->set_previous_special_track(&special_track, static_cast<std::int32_t>(plug_index));
        special_track.connect_next(static_cast<std::int32_t>(plug_index), custom_track);
    }
    return {};
}

void ParkChunkReader::read_special_track_devices(NLSpecialTrack& special_track, NoLimits2SpecialTrackChunk& track_chunk) {
    if (auto* const transfer_table = const_cast<TransferTableSpecialTrack*>(special_track.as_transfer_table_special_track());
        transfer_table != nullptr) {
        TransferTableSettings settings;
        auto& fields = settings;
        auto const plug_count = track_chunk.plug_connections.size();
        ASSERT(plug_count < std::size_t(INT32_MAX));

        fields.plug_count = static_cast<std::uint32_t>(plug_count);
        std::unique_ptr<engine::ChunkedFileChunk> const* section_owner = nullptr;
        if (transfer_table->transfer_mode == SpecialTrackType::tilt_track) {
            if (auto* const tilt = owned_chunk<NoLimits2TiltTrackChunk>(track_chunk.tilt_track); tilt != nullptr) {
                fields.drop_angle = tilt->drop_angle;
                fields.table_length = tilt->table_length;
                fields.wait_before_drop = static_cast<double>(tilt->wait_before_drop);
                fields.wait_after_drop = static_cast<double>(tilt->wait_after_drop);
                fields.display_structure = tilt->display_structure;
                section_owner = &tilt->section;
            }
        } else {
            if (auto* const table = owned_chunk<NoLimits2TransferTableChunk>(track_chunk.transfer_table); table != nullptr) {
                fields.table_length = table->table_length;
                fields.lane_spacing = table->lane_spacing;
                fields.transfer_count = table->default_track_index;
                fields.display_structure = table->display_structure;
                section_owner = &table->section;
            }
        }
        transfer_table->set_settings(settings);
        if (section_owner != nullptr) {
            auto* const section_chunk = owned_chunk<NoLimits2SectionChunk>(*section_owner);
            if (section_chunk != nullptr && section_chunk->settings.type == SectionType::brake) {
                auto& branches = transfer_table->branch_tracks;
                ASSERT_VECTOR_INDEX(0, branches.size());
                branches[0]->segment_section_part().section.apply_settings(section_chunk->settings);
            }
        }
    }
    if (auto* const switch_track = const_cast<SwitchTrackSpecialTrack*>(special_track.as_switch_track());
        switch_track != nullptr) {
        if (auto* const switch_chunk = owned_chunk<NoLimits2SwitchTrackChunk>(track_chunk.switch_track); switch_chunk != nullptr) {
            SwitchTrackStyle style{};
            style.default_track = static_cast<std::int32_t>(switch_chunk->default_track_index) > 0 ? 1 : 0;
            style.mirrored = static_cast<SwitchTrackSides>(static_cast<std::uint8_t>(switch_chunk->mirrored));
            style.motion = static_cast<SwitchMotion>(static_cast<std::uint8_t>(switch_chunk->motion));
            style.display_structure = switch_chunk->display_structure;
            switch_track->set_style(style);
        }
    }
}

void ParkChunkReader::read_special_track_branches(NLSpecialTrack& special_track, NoLimits2SpecialTrackChunk& track_chunk,
                                                  TrackStyle const* style_remap_table) {
    auto const branch_count = static_cast<std::int32_t>(special_track.branch_tracks.size());
    auto const segment_count = static_cast<std::int32_t>(track_chunk.branch_segment_chunks.size());
    auto const count = segment_count < branch_count ? segment_count : branch_count;
    for (std::int32_t index = 0; index < count; ++index) {
        auto* const track = static_cast<BranchTrack*>(special_track.track_at(index));
        auto& segment = as_chunk<NoLimits2SegmentChunk>(track_chunk.branch_segment_chunks[static_cast<std::size_t>(index)]);
        if (style_remap_table != nullptr) {
            style_remap_table->convert_segment_style(&segment.settings.style_slot, info_version);
        }
        track->segment_section_part().segment.settings = segment.settings;
    }
}

namespace {
constexpr std::int32_t MAXIMUM_LAYERS = 8;

void assign_listed_path(engine::FilePath& target, std::vector<engine::FilePath> const& listed, std::size_t index) {
    if (listed.size() > index) {
        target.assign(listed[index]);
    } else {
        target.clear();
    }
}
}

void ParkChunkReader::read_terrain() {
    step.set(2, "Creating Terrain Object");
    if (park.terrain != nullptr) {
        ASSERT(park.terrain->owner_park == &park);
        park.terrain->owner_park = nullptr;
        park.terrain.reset();
    }
    if (park_file.terrain == nullptr || coasters_only) {
        return;
    }
    auto& chunk = *static_cast<NoLimits2TerrainChunk*>(park_file.terrain.get());
    std::vector<engine::FilePath> listed_paths;
    ASSERT(park.terrain == nullptr);
    park.terrain = std::make_unique<Terrain>(job);
    auto& terrain = *park.terrain;
    terrain.owner_park = &park;
    {
        WaterTextureSettings water{};
        water.diffuse_texture = chunk.water.diffuse_texture;
        water.bump_texture = chunk.water.bump_texture;
        water.assign_values(chunk.water);
        directory.resolve_relative(water.diffuse_texture, water.diffuse_texture);
        directory.resolve_relative(water.bump_texture, water.bump_texture);
        terrain.water.diffuse_texture.assign(water.diffuse_texture);
        terrain.water.bump_texture.assign(water.bump_texture);
        terrain.water.assign_values(water);
    }
    auto const requested_layers = std::min(chunk.layer_count, MAXIMUM_LAYERS);
    auto const layer_count = requested_layers > 1 ? requested_layers : 1;
    if (chunk.layer_count > 0) {
        for (std::int32_t layer_index = 0; layer_index < layer_count; ++layer_index) {
            auto const& source = chunk.layers[static_cast<std::size_t>(layer_index)];
            TerrainLayerValues layer(terrain.texture_layers[static_cast<std::size_t>(layer_index)]);
            layer.name = source.name;
            layer.autopaint_enabled = source.autopaint_enabled;
            for (std::size_t texture = 0; texture < source.textures.size(); ++texture) {
                directory.resolve_relative(source.textures[texture], layer.textures[texture]);
            }
            read_terrain_extra_layer_data(chunk, layer_index, layer);
            read_terrain_user_layer_data(chunk, layer_index, terrain);
            directory.resolve_relative_paths(source.listed_paths.c_str(), false, listed_paths);
            for (std::size_t listed = 0; listed < layer.listed_paths.size(); ++listed) {
                assign_listed_path(layer.listed_paths[listed], listed_paths, listed);
            }
            directory.resolve_relative(source.autoplant_object, layer.autoplant_object);
            layer.texture_repeats = {std::fabs(source.texture_repeats[0]), std::fabs(source.texture_repeats[1]), std::fabs(source.texture_repeats[2])};
            layer.height_trapezoid = source.height_trapezoid;
            layer.slope_trapezoid = source.slope_trapezoid;
            layer.height_trapezoid.complete(source.inner_points_given, -50.0f, 1000.0f);
            layer.slope_trapezoid.complete(source.inner_points_given, 0.0f, 90.0f);
            layer.strength_and_noise_strength = {engine::unit_clamped(source.strength_and_noise_strength[0]),
                                                 engine::unit_clamped(source.strength_and_noise_strength[1])};
            layer.noise_scale = engine::unit_clamped(source.noise_scale);
            layer.noise_contrast = std::fmax(source.relative_noise_contrast + 1.0f, 0.0f);
            layer.noise_bias = engine::unit_clamped(source.relative_noise_bias + 0.5f);
            layer.height_map_enabled = source.height_map_enabled;
            layer.height_map_scale = source.height_map_scale;
            if (!source.coverage_and_noise_current) {
                TerrainLayerValues::convert_legacy_coverage_and_noise(layer.strength_and_noise_strength[0], layer.strength_and_noise_strength[1]);
            }
            terrain.set_layer(layer_index, layer);
        }
    }
    if (chunk.width >= 1 && chunk.height >= 1 && terrain.vertex_count_z >= 1) {
        auto const vertex_count_x = terrain.vertex_count_x;
        auto const vertex_count_z = terrain.vertex_count_z;
        for (std::int32_t z = 0; z != vertex_count_z; ++z) {
            auto const height_difference = chunk.height - vertex_count_z;
            auto const centered_z = z + height_difference / 2;
            auto const source_z = centered_z > 0 ? std::min(centered_z, chunk.height - 1) : 0;
            for (std::int32_t x = 0; x < vertex_count_x; ++x) {
                auto& vertex = terrain.vertices[static_cast<std::size_t>(terrain.vertex_count_z * x + z)];
                auto const width_difference = chunk.width - vertex_count_x;
                auto const centered_x = x + width_difference / 2;
                auto const source_x = centered_x > 0 ? std::min(centered_x, chunk.width - 1) : 0;
                auto const& source = chunk.cells[static_cast<std::size_t>(chunk.width * source_z + source_x)];
                vertex.height = source.height;
                vertex.layer_weights = source.layer_weights;
                vertex.normalize_weights(layer_count);
            }
        }
    }
    terrain.finish(layer_count);
}

void ParkChunkReader::read_terrain_extra_layer_data(NoLimits2TerrainChunk const& chunk, std::int32_t layer_index, TerrainLayerValues& layer) {
    for (auto const& extra_chunk : chunk.extra_layer_data) {
        auto const& extra = as_chunk<NoLimits2TerrainExtraLayerData>(extra_chunk);
        if (extra.layer_index != static_cast<std::uint32_t>(layer_index)) {
            continue;
        }
        directory.resolve_relative(extra.detail_mask_texture, layer.detail_mask_texture);
        layer.detail_mode = extra.detail_mode;
        layer.detail_fade_start = std::fabs(extra.detail_fade_start);
        layer.detail_fade_end = std::fabs(extra.detail_fade_end);
        if (layer.detail_fade_end < layer.detail_fade_start) {
            std::swap(layer.detail_fade_start, layer.detail_fade_end);
        }
        layer.detail_mask_repeats = std::fabs(extra.detail_mask_repeats);
        layer.description = extra.description;
        return;
    }
}

void ParkChunkReader::read_terrain_user_layer_data(NoLimits2TerrainChunk const& chunk, std::int32_t layer_index, Terrain& terrain) {
    auto const layer_flag = static_cast<std::uint8_t>(1u << layer_index);
    for (auto const& user_chunk : chunk.user_layer_data) {
        auto const& user = as_chunk<NoLimits2TerrainUserLayerData>(user_chunk);
        if (user.layer_index != static_cast<std::uint32_t>(layer_index)) {
            continue;
        }
        for (auto const& vertex : user.vertices) {
            if (vertex.x >= terrain.vertex_count_x || vertex.z >= terrain.vertex_count_z) {
                continue;
            }
            terrain.vertices[static_cast<std::size_t>(terrain.vertex_count_z * vertex.x + vertex.z)].manual_layer_flags |= layer_flag;
        }
    }
}
}
