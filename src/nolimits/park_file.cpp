#include "nolimits/park_file.hpp"

#include "engine/allege.hpp"
#include "engine/intern/memory_file.hpp"
#include "engine/v_string_w.hpp"
#include "nolimits/beam_node.hpp"
#include "nolimits/no_limits2_additional1_scenery_info_chunk.hpp"
#include "nolimits/no_limits2_additional2_scenery_info_chunk.hpp"
#include "nolimits/no_limits2_beam_chunk.hpp"
#include "nolimits/no_limits2_car_chunk.hpp"
#include "nolimits/no_limits2_coaster_chunk.hpp"
#include "nolimits/no_limits2_coaster_extra_data_chunk.hpp"
#include "nolimits/no_limits2_custom_friction_chunk.hpp"
#include "nolimits/no_limits2_custom_track_chunk.hpp"
#include "nolimits/no_limits2_file_scripts_chunk.hpp"
#include "nolimits/no_limits2_footer_nodes_chunk.hpp"
#include "nolimits/no_limits2_four_d_parameter_point_chunk.hpp"
#include "nolimits/no_limits2_free_nodes_chunk.hpp"
#include "nolimits/no_limits2_individual_car_setup_chunk.hpp"
#include "nolimits/no_limits2_info_chunk.hpp"
#include "nolimits/no_limits2_park_file.hpp"
#include "nolimits/no_limits2_roll_point_chunk.hpp"
#include "nolimits/no_limits2_scenery_instance_script_param_chunk.hpp"
#include "nolimits/no_limits2_script_chunk.hpp"
#include "nolimits/no_limits2_section_chunk.hpp"
#include "nolimits/no_limits2_segment_chunk.hpp"
#include "nolimits/no_limits2_separator_point_chunk.hpp"
#include "nolimits/no_limits2_special_track_chunk.hpp"
#include "nolimits/no_limits2_style_option_chunk.hpp"
#include "nolimits/no_limits2_support_prefab_parameter_chunk.hpp"
#include "nolimits/no_limits2_support_rail_node_point_chunk.hpp"
#include "nolimits/no_limits2_supports_chunk.hpp"
#include "nolimits/no_limits2_supports_prefab_table_chunk.hpp"
#include "nolimits/no_limits2_switch_track_chunk.hpp"
#include "nolimits/no_limits2_tilt_track_chunk.hpp"
#include "nolimits/no_limits2_track_trigger_point_chunk.hpp"
#include "nolimits/no_limits2_train_chunk.hpp"
#include "nolimits/no_limits2_transfer_table_chunk.hpp"
#include "nolimits/no_limits2_user_texture_scenery_info_chunk.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
using engine::ChunkedFile;
using engine::File;

constexpr std::uint32_t node_flags_mask = 0x3ffffff;
constexpr std::uint32_t VERSION_SIZE = 4;
constexpr std::uint8_t largest_beam_marker_type = 6;
constexpr std::size_t PREFAB_PARAMETER_COUNT = 3;
constexpr std::size_t MAXIMUM_SIGNED_TABLE_COUNT = 0x7ffffffe;

}

void NoLimits2InfoChunk::write(File* file) const {
    ChunkedFile::write_bytes(file, VERSION_SIZE, &version);
    ChunkedFile::write_bool(file, loading_panel_at_bottom);
    ChunkedFile::write_padding(file, 0x1a);
    ChunkedFile::write_bool(file, weather_override_enabled);
    ChunkedFile::write_float(file, override_rain);
    ChunkedFile::write_float(file, override_snow);
    ChunkedFile::write_float(file, override_wind);
    ChunkedFile::write_float(file, override_fog);
    ChunkedFile::write_float(file, override_cloud);
    ChunkedFile::write_float(file, override_overcast);
    ChunkedFile::write_float(file, override_thunder);
    ChunkedFile::write_uint32(file, 0);
    ChunkedFile::write_wide_text(file, nullptr);
    ChunkedFile::write_unicode_string(file, author);
    ChunkedFile::write_unicode_string(file, description);
    ChunkedFile::write_path(file, &preview_image);
    ChunkedFile::write_path(file, &environment);
    ChunkedFile::write_empty_wide_texts(file, 3);
    ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(selected_coaster_index));
    ChunkedFile::write_bool(file, date_override_enabled);
    ChunkedFile::write_uint32(file, override_month);
    ChunkedFile::write_uint32(file, override_day);
    ChunkedFile::write_uint32(file, override_hour);
    ChunkedFile::write_uint32(file, override_minute);
    ChunkedFile::write_bool(file, initial_position_enabled);
    ChunkedFile::write_vector3(file, initial_position);
    ChunkedFile::write_float(file, initial_yaw);
    ChunkedFile::write_float(file, initial_pitch);
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(initial_view));
    ChunkedFile::write_uint8(file, reserved);
    ChunkedFile::write_padding(file, 0x14);
}

void NoLimits2InfoChunk::read(File* file) {
    ChunkedFile::read_bytes(file, VERSION_SIZE, &version);
    loading_panel_at_bottom = ChunkedFile::read_bool(file);
    ChunkedFile::skip(file, 0x1a);
    weather_override_enabled = ChunkedFile::read_bool(file);
    override_rain = ChunkedFile::read_float(file);
    override_snow = ChunkedFile::read_float(file);
    override_wind = ChunkedFile::read_float(file);
    override_fog = ChunkedFile::read_float(file);
    override_cloud = ChunkedFile::read_float(file);
    override_overcast = ChunkedFile::read_float(file);
    override_thunder = ChunkedFile::read_float(file);
    ChunkedFile::read_uint32(file);
    ChunkedFile::read_wide_text(file, nullptr);
    ChunkedFile::read_unicode_string(file, author);
    ChunkedFile::read_unicode_string(file, description);
    ChunkedFile::read_path(file, &preview_image);
    ChunkedFile::read_path(file, &environment);
    ChunkedFile::skip_wide_texts(file, 3);
    selected_coaster_index = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
    date_override_enabled = ChunkedFile::read_bool(file);
    override_month = ChunkedFile::read_uint32(file);
    override_day = ChunkedFile::read_uint32(file);
    override_hour = ChunkedFile::read_uint32(file);
    override_minute = ChunkedFile::read_uint32(file);
    initial_position_enabled = ChunkedFile::read_bool(file);
    initial_position = ChunkedFile::read_vector3(file);
    initial_yaw = ChunkedFile::read_float(file);
    initial_pitch = ChunkedFile::read_float(file);
    initial_view = clamped_choice<std::uint32_t>(ChunkedFile::read_uint8(file), 3);
    reserved = ChunkedFile::read_uint8(file);
    ChunkedFile::skip(file, 0x14);
}

void NoLimits2FreeNodesChunk::read(File* file) {
    ChunkedFile::skip(file, 8);
    auto const count = ChunkedFile::read_element_count(file);
    nodes.resize(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        auto& node = nodes[index];
        node.position.x = static_cast<float>(ChunkedFile::read_double(file));
        node.position.y = static_cast<float>(ChunkedFile::read_double(file));
        node.position.z = static_cast<float>(ChunkedFile::read_double(file));
        node.flags = ChunkedFile::read_uint32(file) & node_flags_mask;
    }
    ChunkedFile::skip(file, 8);
}

void NoLimits2FooterNodesChunk::read(File* file) {
    ChunkedFile::skip(file, 8);
    auto const count = ChunkedFile::read_element_count(file);
    nodes.resize(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        auto& node = nodes[index];
        node.position.x = static_cast<float>(ChunkedFile::read_double(file));
        node.position.y = static_cast<float>(ChunkedFile::read_double(file));
        node.position.z = static_cast<float>(ChunkedFile::read_double(file));
        node.rotation = ChunkedFile::read_float(file);
        node.height_offset = ChunkedFile::read_float(file);
        node.connection_type = ChunkedFile::read_uint32(file);
        node.flags = ChunkedFile::read_uint32(file) & node_flags_mask;
        node.color = ChunkedFile::read_color(file);
        node.base_type = ChunkedFile::read_uint32(file);
        ChunkedFile::skip(file, 9);
    }
    ChunkedFile::skip(file, 8);
}

void NoLimits2BeamChunk::read(File* file) {
    ChunkedFile::skip(file, 8);
    auto const count = ChunkedFile::read_element_count(file);
    beams.resize(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        auto& beam = beams[index];
        beam.start = BeamNode::read(file);
        beam.end = BeamNode::read(file);
        beam.beam_type = ChunkedFile::read_uint32(file);
        beam.flags = ChunkedFile::read_uint32(file) & node_flags_mask;
        beam.size.x = ChunkedFile::read_float(file);
        beam.size.y = ChunkedFile::read_float(file);
        beam.roll = ChunkedFile::read_float(file);
        beam.color = ChunkedFile::read_color(file);
        beam.start_extension = ChunkedFile::read_float(file);
        beam.end_extension = ChunkedFile::read_float(file);
        beam.offset_x = ChunkedFile::read_float(file);
        beam.start_height_offset = ChunkedFile::read_float(file);
        beam.end_height_offset = ChunkedFile::read_float(file);
        ChunkedFile::skip(file, 0xd);
        auto const marker_count = ChunkedFile::read_element_count(file);
        beam.markers.resize(marker_count);
        for (std::uint32_t marker_index = 0; marker_index < marker_count; ++marker_index) {
            auto& marker = beam.markers[marker_index];
            marker.position = ChunkedFile::read_float(file);
            marker.type = static_cast<BeamNodeType>(clamped_choice(ChunkedFile::read_uint8(file), largest_beam_marker_type));
            ChunkedFile::skip(file, 0xb);
        }
    }
    ChunkedFile::skip(file, 8);
}

void NoLimits2ScriptChunk::write(File* file) const {
    ChunkedFile::write_unicode_string(file, script.description);
    ChunkedFile::write_path(file, &script.preview_path);
    ChunkedFile::write_path(file, &script.class_path);
    ChunkedFile::write_unicode_string(file, script.class_name);
    auto const count = checked_count(script.resources.size(), MAXIMUM_SIGNED_TABLE_COUNT);
    ChunkedFile::write_uint32(file, count);
    for (auto const& [parameter_name, parameter_path] : script.resources) {
        ChunkedFile::write_unicode_string(file, parameter_name);
        ChunkedFile::write_path(file, &parameter_path);
    }
    ChunkedFile::write_bool(file, script.shared_vm);
    ChunkedFile::write_padding(file, 7);
}

void NoLimits2SupportPrefabParameterChunk::write(File* file) const {
    ASSERT(static_cast<std::uint32_t>(param_index) < PREFAB_PARAMETER_COUNT);
    ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(param_index));
    ChunkedFile::write_double(file, rail_node_point->prefab_parameters[static_cast<std::size_t>(param_index)]);
}

void NoLimits2SectionChunk::StationChunk::write(File* file) const {
    ChunkedFile::write_bool(file, settings->transport_enabled);
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(settings->transport_type));
    ChunkedFile::write_double(file, settings->transport_speed);
    ChunkedFile::write_double(file, settings->transport_acceleration);
    ChunkedFile::write_double(file, settings->transport_deceleration);
    ChunkedFile::write_double(file, settings->brake_deceleration);
    ChunkedFile::write_double(file, settings->dispatch_time_mean);
    ChunkedFile::write_double(file, settings->minimum_dispatch_time);
    ChunkedFile::write_double(file, settings->maximum_dispatch_time);
    ChunkedFile::write_double(file, settings->dispatch_time_deviation);
    ChunkedFile::write_bool(file, settings->brake_opened_by_transport);
    ChunkedFile::write_double(file, settings->launch_acceleration);
    ChunkedFile::write_double(file, settings->launch_speed);
    ChunkedFile::write_bool(file, settings->gates_disabled);
    ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(settings->pass_through_count));
    ChunkedFile::write_bool(file, settings->shuttle_backwards_start);
    ChunkedFile::write_uint32(file, settings->station_id);
    auto const& stations = settings->synchronized_stations;
    auto const count = checked_count(stations.size(), MAXIMUM_SIGNED_TABLE_COUNT);
    ChunkedFile::write_uint32(file, count);
    for (std::size_t index = 0; index < stations.size(); ++index) {
        ChunkedFile::write_uint32(file, settings->synchronized_stations[index]);
    }
    ChunkedFile::write_double(file, settings->extra_block_length);
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(settings->brake_type));
    ChunkedFile::write_bool(file, settings->right_entrance);
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(settings->station_display));
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(settings->entrance_stairs));
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(settings->exit_stairs));
    ChunkedFile::write_bool(file, true);
    ChunkedFile::write_color(file, settings->station_colors[2]);
    ChunkedFile::write_color(file, settings->station_colors[1]);
    ChunkedFile::write_color(file, settings->station_colors[0]);
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(settings->control_panel));
    ChunkedFile::write_padding(file, 0x8d);
}

void NoLimits2ParkFile::write(File* file) const {
    ChunkedFile::write_bytes(file, VERSION_SIZE, &version);
}

void NoLimits2ParkFile::read(File* file) {
    ChunkedFile::read_bytes(file, VERSION_SIZE, &version);
}

namespace {
constexpr std::uint32_t DEFAULT_EXTRA_DATA_SHADE = 0xff000000;

}

template <typename Chunk>
ChunkedFileChunk* NoLimits2SectionChunk::install_new_section_owned_chunk(std::unique_ptr<ChunkedFileChunk>& owner, SectionSettings* section_settings) {
    return install_new_chunk<Chunk>(owner, [section_settings](Chunk& created) { created.settings = section_settings; });
}

template <typename Chunk>
ChunkedFileChunk* NoLimits2SectionChunk::existing_or_new_section_owned_chunk(std::unique_ptr<ChunkedFileChunk>& owner, SectionSettings* section_settings) {
    if (owner != nullptr) {
        return owner.get();
    }
    return install_new_section_owned_chunk<Chunk>(owner, section_settings);
}

ChunkedFileChunk* NoLimits2CoasterChunk::create_sub_chunk(File*, std::uint32_t sub_identifier, std::uint32_t, ChunkedFileChunkOwner*) {
    switch (sub_identifier) {
    case chunk_identifier("CUTK"):
        return append_new_chunk<NoLimits2CustomTrackChunk>(custom_tracks);
    case chunk_identifier("SPTK"):
        return append_new_chunk<NoLimits2SpecialTrackChunk>(special_tracks);
    case chunk_identifier("TRAI"):
        return append_new_chunk<NoLimits2TrainChunk>(trains);
    case chunk_identifier("SCRT"):
        return append_new_chunk<NoLimits2ScriptChunk>(scripts, [](NoLimits2ScriptChunk& chunk) { chunk.initialize_script(); });
    case chunk_identifier("CSOP"):
        return append_new_chunk<NoLimits2StyleOptionChunk>(style_options);
    case chunk_identifier("FSCR"):
        return install_new_chunk<NoLimits2FileScriptsChunk>(file_scripts);
    case chunk_identifier("SUPP"):
        return install_new_chunk<NoLimits2SupportsChunk>(supports);
    case chunk_identifier("CUFR"):
        return install_new_chunk<NoLimits2CustomFrictionChunk>(custom_friction);
    case chunk_identifier("COAX"):
        return install_new_chunk<NoLimits2CoasterExtraDataChunk>(extra_data, [](NoLimits2CoasterExtraDataChunk& created) {
            created.nylon_color = PackedColor{0xffffffff};
            created.floor_color = PackedColor{DEFAULT_EXTRA_DATA_SHADE};
        });
    default:
        return nullptr;
    }
}

ChunkedFileChunk* NoLimits2SectionChunk::create_sub_chunk(File*, std::uint32_t sub_identifier, std::uint32_t, ChunkedFileChunkOwner*) {
    switch (sub_identifier) {
    case chunk_identifier("STOR"):
        return install_new_section_owned_chunk<StorageChunk>(storage, &settings);
    case chunk_identifier("STTN"):
        return install_new_section_owned_chunk<StationChunk>(station, &settings);
    case chunk_identifier("BRKE"):
        return install_new_section_owned_chunk<BrakeChunk>(brake, &settings);
    case chunk_identifier("LIFT"):
        return install_new_section_owned_chunk<LiftChunk>(lift, &settings);
    case chunk_identifier("TRNS"):
        return install_new_section_owned_chunk<TransportChunk>(transport, &settings);
    default:
        return nullptr;
    }
}

ChunkedFileChunk* NoLimits2SectionChunk::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner*) const {
    if (index != 0) {
        return nullptr;
    }
    auto& section = const_cast<NoLimits2SectionChunk&>(*this);
    switch (settings.type) {
    case SectionType::station:
        return existing_or_new_section_owned_chunk<StationChunk>(section.station, &section.settings);
    case SectionType::lift:
        return existing_or_new_section_owned_chunk<LiftChunk>(section.lift, &section.settings);
    case SectionType::transport:
        return existing_or_new_section_owned_chunk<TransportChunk>(section.transport, &section.settings);
    case SectionType::brake:
        return existing_or_new_section_owned_chunk<BrakeChunk>(section.brake, &section.settings);
    case SectionType::storage:
        return existing_or_new_section_owned_chunk<StorageChunk>(section.storage, &section.settings);
    default:
        return nullptr;
    }
}

ChunkedFileChunk* NoLimits2SupportRailNodePointChunk::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner* owner) const {
    std::uint32_t position = 0;
    for (std::int32_t parameter = 0; parameter < static_cast<std::int32_t>(PREFAB_PARAMETER_COUNT); ++parameter) {
        if (prefab_parameters[static_cast<std::size_t>(parameter)] == 0.0) {
            continue;
        }
        if (position != index) {
            ++position;
            continue;
        }
        auto created = std::make_unique<NoLimits2SupportPrefabParameterChunk>();
        created->rail_node_point = const_cast<NoLimits2SupportRailNodePointChunk*>(this);
        created->param_index = parameter;
        *owner = std::move(created);
        return owner->get();
    }
    return nullptr;
}

std::unique_ptr<ChunkedFileChunk> NoLimits2ParkFile::create_chunk(ChunkClass chunk_class) {
    switch (chunk_class) {
    case ChunkClass::style_option:
        return std::make_unique<NoLimits2StyleOptionChunk>();
    case ChunkClass::file_scripts:
        return std::make_unique<NoLimits2FileScriptsChunk>();
    case ChunkClass::script: {
        auto created = std::make_unique<NoLimits2ScriptChunk>();
        created->initialize_script();
        return created;
    }
    case ChunkClass::special_track:
        return std::make_unique<NoLimits2SpecialTrackChunk>();
    case ChunkClass::supports:
        return std::make_unique<NoLimits2SupportsChunk>();
    case ChunkClass::train:
        return std::make_unique<NoLimits2TrainChunk>();
    case ChunkClass::extra_data: {
        auto created = std::make_unique<NoLimits2CoasterExtraDataChunk>();
        created->nylon_color = PackedColor{0xffffffff};
        created->floor_color = PackedColor{DEFAULT_EXTRA_DATA_SHADE};
        return created;
    }
    case ChunkClass::custom_friction:
        return std::make_unique<NoLimits2CustomFrictionChunk>();
    case ChunkClass::custom_track:
        return std::make_unique<NoLimits2CustomTrackChunk>();
    case ChunkClass::free_nodes:
        return std::make_unique<NoLimits2FreeNodesChunk>();
    case ChunkClass::footer_nodes:
        return std::make_unique<NoLimits2FooterNodesChunk>();
    case ChunkClass::beams:
        return std::make_unique<NoLimits2BeamChunk>();
    case ChunkClass::prefab_table:
        return std::make_unique<NoLimits2SupportsPrefabTableChunk>();
    case ChunkClass::roll_point:
        return std::make_unique<NoLimits2RollPointChunk>();
    case ChunkClass::separator_point:
        return std::make_unique<NoLimits2SeparatorPointChunk>();
    case ChunkClass::four_d_parameter_point:
        return std::make_unique<NoLimits2FourDParameterPointChunk>();
    case ChunkClass::track_trigger_point:
        return std::make_unique<NoLimits2TrackTriggerPointChunk>();
    case ChunkClass::support_rail_node_point: {
        auto created = std::make_unique<NoLimits2SupportRailNodePointChunk>();
        created->color = PackedColor{0xff000000};
        return created;
    }
    case ChunkClass::segment:
        return std::make_unique<NoLimits2SegmentChunk>();
    case ChunkClass::section:
        return std::make_unique<NoLimits2SectionChunk>();
    case ChunkClass::transfer_table:
        return std::make_unique<NoLimits2TransferTableChunk>();
    case ChunkClass::tilt_track:
        return std::make_unique<NoLimits2TiltTrackChunk>();
    case ChunkClass::switch_track:
        return std::make_unique<NoLimits2SwitchTrackChunk>();
    case ChunkClass::car:
        return std::make_unique<NoLimits2CarChunk>();
    case ChunkClass::individual_car_setup:
        return std::make_unique<NoLimits2IndividualCarSetupChunk>();
    case ChunkClass::additional1_scenery_info: {
        auto created = std::make_unique<NoLimits2Additional1SceneryInfoChunk>();
        created->instance_index = UINT32_MAX;
        return created;
    }
    case ChunkClass::additional2_scenery_info:
        return std::make_unique<NoLimits2Additional2SceneryInfoChunk>();
    case ChunkClass::user_texture_scenery_info: {
        auto created = std::make_unique<NoLimits2UserTextureSceneryInfoChunk>();
        created->instance_index = UINT32_MAX;
        created->texture_slot = UINT32_MAX;
        return created;
    }
    case ChunkClass::script_parameter: {
        auto created = std::make_unique<NoLimits2SceneryInstanceScriptParamChunk>();
        return created;
    }
    case ChunkClass::support_prefab_parameter:
    case ChunkClass::brake:
    case ChunkClass::transport:
    case ChunkClass::station:
    case ChunkClass::lift:
    case ChunkClass::storage:
    case ChunkClass::control_panel_object_name:
        break;
    }
    return nullptr;
}
}
