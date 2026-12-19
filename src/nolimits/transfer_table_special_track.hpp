#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/device.hpp"
#include "nolimits/rc_sound.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_parameters.hpp"
#include "nolimits/switch_sound_slot.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_listener.hpp"
#include "nolimits/transfer_table_settings.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace nolimits {
struct BlockNode;
struct NLCommand;
struct TransferTableSpecialTrack;
struct NLSpecialTrack;

struct TransferTableSpecialTrack : NLSpecialTrack, TrackTriggerListener {
    TransferTableSpecialTrack(SpecialTrackType type, char const* name);
    ~TransferTableSpecialTrack() override;
    void release_hosted_objects() override;
    SpecialTrackType special_track_type() const override;
    bool resize_connections(std::int32_t socket_count, std::int32_t plug_count) override;
    std::int32_t entry_state() const override;
    std::int32_t state_count() const override;
    std::unique_ptr<BlockNode> block_node(bool scripted) override;
    TransferTableSpecialTrack const* as_transfer_table_special_track() const override;
    void build_branch_objects(engine::JobState* job_state, PathTable* table, CoasterIntern* intern) override;
    void update_selection() override;
    void update_eased_position() override;
    char const* first_state_label() const override;
    char const* second_state_label() const override;
    void apply_style(engine::JobState* job, NLCommand* preceding, CoasterStyle const* previous_style, CoasterStyle const* style) override;
    void initialize_state(engine::JobState* job) override;
    void release_sounds() override;
    void apply_state() override;
    bool switches_instantly() const override;
    void update_branch_hosted_objects() override;
    void update_sound_positions(bool forced) override;
    void refresh_for_style(CoasterStyle const* style) override;
    void bogie_passed(NLTrackTrigger const* trigger, NLTrain* train, std::int32_t gear_index, std::int32_t gear_count, std::int32_t bogie_index,
                      std::int32_t bogie_count) override;

    double table_length = 20.0;
    double lane_spacing = 3.0;
    double wait_before_drop = 3.0;
    double wait_after_drop = 3.0;
    double drop_angle = 90.0;
    std::int32_t table_state_count = 0;
    std::int32_t configured_entry_state = 0;
    std::uint8_t display_structure = 0;
    SpecialTrackParameters table_parameters;
    std::int32_t table_branch = -1;
    SpecialTrackType transfer_mode = SpecialTrackType::none;
    std::array<SwitchSoundSlot, 2> sound_slots;
    engine::IntrusivePointer<engine::GameObject> tilt_table_object;
    bool switches_when_empty = false;
    bool switched_links = false;

    void set_settings(TransferTableSettings const& settings);
    void force_brake_section_settings(SectionSettings* settings) const;
    SpecialTrackParameters& parameters();
    bool table_occupied() const;
    std::int32_t exit_state() const;
    bool state_selected() const;
    NLSection& first_branch_section();
};
}
