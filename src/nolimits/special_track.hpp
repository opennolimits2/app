#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/branch_track.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/sound_reference.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/special_track_parameters.hpp"
#include "nolimits/switch_track_device.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_listener.hpp"
#include "nolimits/transfer_table_settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace engine {

struct GameObject;
struct JobState;

}

namespace nolimits {

struct BranchSnapshots;
struct BaseTrack;
struct SwitchTrackStyle;
struct BlockNode;
struct BranchTrack;
struct Track;
struct NLCoaster;
struct CoasterStyle;
struct NLCommand;
struct SpecialTrackParameters;
struct SpecialTrackPickObject;
struct SwitchTrackSpecialTrack;
struct SwitchTrackForkSpecialTrack;
struct SwitchTrackMergeSpecialTrack;
struct TransferTableSpecialTrack;
struct SectionSettings;

struct CoasterIntern;
struct PathTable;
struct NLTrackTrigger;
struct NLTrain;

enum class SwitchMotion {
    shift = 0,
    roll = 1,
    swing = 2,
};

enum class SwitchTrackSides {
    left_and_right = 0,
    straight_and_left = 1,
    straight_and_right = 2,
};

enum class SpecialTrackType {
    none = 0,
    switch_track_fork = 1,
    switch_track_merge = 2,
    transfer_table = 3,
    tilt_track = 4,
};

struct NLSpecialTrack;

enum class ManualSwitchRequest {
    next_state = 15,
    previous_state = 16,
};

struct NLSpecialTrack {
    explicit NLSpecialTrack(char const* name_text);
    virtual ~NLSpecialTrack();
    virtual void release_hosted_objects();
    virtual SpecialTrackType special_track_type() const = 0;
    virtual bool resize_connections(std::int32_t socket_count, std::int32_t plug_count);
    virtual std::int32_t entry_state() const = 0;
    virtual std::int32_t state_count() const = 0;
    virtual std::unique_ptr<BlockNode> block_node(bool scripted) = 0;
    virtual SwitchTrackSpecialTrack const* as_switch_track() const;
    virtual SwitchTrackMergeSpecialTrack const* as_merge_special_track() const;
    virtual SwitchTrackForkSpecialTrack const* as_fork_special_track() const;
    virtual TransferTableSpecialTrack const* as_transfer_table_special_track() const;
    virtual void build_branch_objects(engine::JobState* job_state, PathTable* table, CoasterIntern* intern);
    virtual void update_selection() = 0;
    virtual void update_eased_position() = 0;
    virtual char const* first_state_label() const;
    virtual char const* second_state_label() const;
    virtual void apply_style(engine::JobState* job, NLCommand* preceding, CoasterStyle const* previous_style, CoasterStyle const* style);
    virtual void initialize_state(engine::JobState* job);
    virtual void update(float time_step);
    virtual void release_sounds();
    virtual void apply_state() = 0;
    virtual bool switches_instantly() const;
    virtual void update_branch_hosted_objects();
    virtual void update_sound_positions(bool forced);
    virtual void refresh_for_style(CoasterStyle const* style) = 0;

    NLCoaster* owner_coaster = nullptr;
    std::vector<SpecialTrackConnection> previous_connections;
    std::vector<SpecialTrackConnection> next_connections;
    std::vector<engine::IntrusivePointer<BranchTrack>> branch_tracks;
    std::vector<engine::IntrusivePointer<engine::GameObject>> hosted_objects;
    std::int32_t state = -1;
    std::int32_t applied_state = -1;
    std::int32_t target_state = -1;
    float position = 0;
    float eased_position = 0;
    float switch_time = 5.0f;
    float speed = 0.2f;
    bool state_one_selected = false;
    bool state_zero_selected = false;
    bool can_manual_switch_direction = false;
    bool resets_blocks = false;
    bool moved = false;
    bool locked = false;
    std::string track_name;
    engine::Vector3<double> placement_position;
    engine::Vector3<double> placement_rotation;
    engine::Matrix4x3rm<double> frame;
    engine::Matrix4x3rm<double> placement_frame;
    engine::IntrusivePointer<SpecialTrackPickObject> pick_object;
    std::unique_ptr<SwitchTrackDevice> device;

    std::string const& name() const {
        return track_name;
    }

    SwitchTrackSpecialTrack const* swing_catwalk_switch() const;

    std::string& name() {
        return track_name;
    }

    void set_placement(engine::Vector3<double> const& position, engine::Vector3<double> const& rotation);
    void step_state_for_pick(std::uint64_t pick_index);
    void set_name(std::string const& new_name);
    void set_owner(NLCoaster* coaster);
    void request_manual_switch(ManualSwitchRequest request);
    void apply_style_change_offset(engine::JobState* job, NLCommand* preceding, CoasterStyle const* previous_style,
                                   CoasterStyle const* style);

    void next_connection_frame(std::int32_t index, engine::Matrix4x3rm<double>& out) const;
    void previous_connection_frame(std::int32_t index, engine::Matrix4x3rm<double>& out) const;
    BaseTrack* track_at(std::int32_t index) const;
    engine::Vector3<double> previous_connection_position(std::int32_t index) const;
    engine::Vector3<double> next_connection_position(std::int32_t index) const;
    std::int32_t branch_index(BranchTrack const* branch) const;
    bool next_connection_target(std::int32_t branch, void const** connected, std::int32_t* connection_index) const;
    bool previous_connection_target(std::int32_t branch, void const** connected, std::int32_t* connection_index) const;
    std::int32_t next_connection_branch(std::int32_t index) const;
    std::int32_t previous_connection_branch(std::int32_t index) const;
    void set_state(std::int32_t new_state, bool immediately);
    void set_switch_time(float time);
    void disconnect_branch(std::int32_t branch);
    void connect_branches(std::int32_t previous_branch, std::int32_t next_branch);
    void update_scene_objects();
    void compute_branch_step_point_positions();
    void compute_branch_cumulative_arc_lengths();
    void compute_branch_parallel_transports();
    void build_branch_rolls();
    void build_branch_traces(engine::Vector2<double> const& heartline_offset, engine::Vector2<double> const& third_trace_offset,
                             engine::Vector2<double> const& fourth_trace_offset);
    void build_branch_sections();
    void detach_branch_sections();
    void remove_branch_trigger_listener(TrackTriggerListener* listener);
    std::int32_t add_branch_track(bool named);
    void reset_for_edit();
    void connect_previous(std::int32_t connection, CustomTrack const* track);
    void connect_next(std::int32_t connection, CustomTrack const* track);
    void write_connection_frame(std::vector<SpecialTrackConnection> const& connections, std::int32_t index, engine::Matrix4x3rm<double>& out) const;
    engine::Matrix4x3rm<double> connection_frame(std::vector<SpecialTrackConnection> const& connections, std::int32_t index) const;
    void finish_state_change();
    void update_branch_device_sound_positions();
    void release_device_sounds_and_unlock();
    bool is_branch_track(std::int32_t branch, Track const* track) const;
    bool is_selectable() const;
    std::int32_t switch_to(std::int32_t direction);
    void update_placement();
    void place_hosted_object(engine::GameObject* object, engine::Matrix4x3rm<float> const& object_frame);
    bool any_branch_segment_tunneled() const;
    std::size_t checked_branch_position(std::int32_t branch) const;
    void advance_position(float time_step, bool decreasing);
    void connect_special_track(std::vector<SpecialTrackConnection>& connections, std::int32_t connection, CustomTrack const* track);
    void capture_branch_settings(BranchSnapshots& snapshots) const;
    BranchTrack& restore_branch(BranchSnapshots& snapshots, std::int32_t index);
    void unlink_previous_connection(std::int32_t state);
    void unlink_next_connection(std::int32_t state);
    void link_previous_connection(std::int32_t state, std::int32_t branch);
    void link_next_connection(std::int32_t state, std::int32_t branch);
    void link_table_track(std::int32_t table_branch, std::int32_t state);

private:
    static void release_sockets(std::vector<SpecialTrackConnection>& sockets, std::int32_t branch);
    static void resize_connection_vector(std::vector<SpecialTrackConnection>& connections, std::size_t count,
                                         NLSpecialTrack const* CustomTrack::*special_track_slot, std::int32_t CustomTrack::*connection_index_slot);
};

}
