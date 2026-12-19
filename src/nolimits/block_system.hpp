#pragma once

#include "engine/flags.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/section_node_state.hpp"
#include "nolimits/station.hpp"
#include "nolimits/track_position.hpp"
#include "nolimits/track_range.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_listener.hpp"
#include "nolimits/track_trigger_point.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace nolimits {
struct NLCoaster;

struct CustomTrack;
struct NLSection;
struct NLSpecialTrack;
struct SpecialTrackConnection;
struct NLTrain;

enum class BlockState {
    no_block,
    offline,
    idle,
    reserved,
    approaching_forward,
    approaching_backward,
    leaving_forward,
    leaving_forward_to_itself,
    leaving_backward,
    leaving_backward_to_itself,
    full_manual_mode,
    passing_forward_to_trigger,
    passing_backward_to_trigger,
    station,
    waiting_for_clear_block,
    waiting_for_advance,
    complete_stopping,
    wait_time_pause,
    pass_through,
    scripted,
};

enum class LampState {
    off = 0,
    lit = 1,
    blinking = 2,
};

enum class BlockMode {
    off = 0,
    automatic = 1,
    manual = 2,
    full_manual = 3,
};

enum class BlockControl {
    available_first = 0,
    advance_forward_possible = 1,
    advance_forward = 2,
    available_second = 3,
    advance_backward_possible = 4,
    advance_backward = 5,
};

enum class BlockNodeStateKey {
    advance_forward_visible = 1,
    advance_backward_visible = 2,
    advance_forward_enabled = 3,
    advance_backward_enabled = 4,
    reports_multiple_trains = 5,
    combined_advance = 7,
};

enum class BlockNodeValueKey {
    scripted_flags = 6,
    lamp_state = 8,
};

enum class ScriptedBlockFlag {
    advance_forward_possible = 1u << 0,
    advance_backward_possible = 1u << 1,
};

enum class CombinedAdvance {
    forward = 1u << 0,
    backward = 1u << 1,
};

}

template <>
inline constexpr bool is_flag_enum<nolimits::ScriptedBlockFlag> = true;

template <>
inline constexpr bool is_flag_enum<nolimits::CombinedAdvance> = true;

namespace nolimits {

struct BlockNode;
struct SwitchTrackSpecialTrack;
struct TransferTableSpecialTrack;

struct BlockVisit {
    BlockNode* node = nullptr;
    std::int32_t track = 0;
};

using BlockVisits = std::vector<BlockVisit>;

void detach_block_trigger_point(NLSection& section, TrackTriggerPoint& point, TrackTriggerListener& listener);
void detach_connection_trigger_point(BaseTrack& track, TrackTriggerPoint& point, TrackTriggerListener& listener);

struct NLSpecialTrack;

struct BlockNode {
    BlockNode(NLSection* new_section, CustomTrack const* new_custom_track, NLSpecialTrack const* new_special_track, NLCoaster* new_coaster);
    virtual ~BlockNode() = 0;
    virtual void describe_state(std::string* text, LampState* lamp_state) const;
    virtual void activate(BlockMode new_mode);
    virtual void update(float time_step);
    virtual void set_mode(BlockMode new_mode);
    virtual bool request_enter_from_previous(NLTrain* train, BlockVisits& visits, BlockNode* previous, bool query_only);
    virtual bool request_enter_from_next(NLTrain* train, BlockVisits& visits, BlockNode* next, bool query_only);
    virtual bool request_next_enter(NLTrain* train, BlockVisits& visits, bool query_only);
    virtual void cancel_approach(BlockVisits& visits, BlockNode* caller);
    virtual bool request_prev_enter(NLTrain* train, BlockVisits& visits, bool query_only);
    virtual void deactivate();
    virtual bool apply_control(std::int32_t control, std::uint32_t value);
    virtual void register_scripted_state(std::int32_t scripted_state, char const* name, LampState lamp_state);
    virtual void set_scripted_state(std::int32_t scripted_state);
    virtual std::int32_t scripted_state() const;
    virtual std::string const* error_message() const;
    virtual bool triggers_occupied() const;
    virtual bool is_scripted() const;
    virtual StationStateMachine const* station() const;
    virtual bool supports_manual_advance_forward() const;
    virtual bool supports_manual_advance_backward();
    virtual bool control_state(std::int32_t control);
    virtual void extend_block(BlockNode* target, BlockNode const* origin, BlockNode const* caller);
    virtual void reset_ranges(double first_train_length);
    virtual void propagate_block_extension();
    virtual BlockNode* find_next_block(BlockVisits& visits, BlockNode* origin) const;

    std::vector<BlockNode*> next_nodes;
    std::vector<BlockNode*> prev_nodes;
    NLSection* section = nullptr;
    NLCoaster* coaster = nullptr;
    std::uint32_t train_mask = 0;
    std::uint8_t train_count = 0;
    BlockState state = BlockState::no_block;
    BlockMode mode = BlockMode::off;
    bool reports_multiple_trains = false;
    TrackRanges ranges;
    TrackRanges extendable_ranges;
    TrackRanges extension_ranges;
    CustomTrack const* custom_track = nullptr;
    NLSpecialTrack const* special_track = nullptr;
    BlockNode* extended_block = nullptr;
    NLTrackPos end_position;
    bool has_block = false;

    std::string const* block_name() const;
    void mark_train(std::int32_t train_index);
    void clear_block_extension();
    std::int32_t train_index(std::int32_t occurrence) const;
    bool reaches_transport_enabled_storage(std::vector<BlockNode*>& visited);
    void add_next_node(BlockNode* node);
    void add_previous_node(BlockNode* node);
    std::int32_t forward_station_distance(std::vector<BlockNode*>& visited);
    std::int32_t backward_station_distance(std::vector<BlockNode*>& visited);
    std::int32_t station_order(std::vector<BlockNode*>& visited, std::int32_t count, bool forward);
    BlockNode* next_block();
    bool state_value(std::int32_t key, std::int32_t* value);
    engine::IntrusivePointer<TrackTriggerPoint> build_trigger_point(bool at_section_end, TrackTriggerListener* listener);
    void detach_section_trigger_point(engine::IntrusivePointer<TrackTriggerPoint>& point, TrackTriggerListener& listener);
    void reset_track_node_ranges();
    bool has_single_next() const;
    bool has_single_previous() const;
    bool shares_track(Track const& track) const;
    std::optional<bool> isolated_ahead() const;
    bool blocked_behind() const;
    bool is_station() const;
    std::int32_t station_distance(std::vector<BlockNode*>& visited, bool forward);
    void extend_transfer_block(TransferTableSpecialTrack const* transfer_table, BlockNode* target, BlockNode const* origin, BlockNode const* caller);
    void add_transfer_table_range(TransferTableSpecialTrack const* transfer_table);
    void propagate_transfer_extension(TransferTableSpecialTrack const* transfer_table);
    void cancel_next_approaches(BlockVisits& visits);
    void add_extension_candidate(std::int32_t candidate);
    void extend_switch_block(SwitchTrackSpecialTrack* const& switch_track, BlockNode* target, BlockNode const* origin, BlockNode const* caller);
    void reset_switch_ranges(SwitchTrackSpecialTrack* const& switch_track, double first_train_length);
    bool advance_controls(CombinedAdvance value);
    bool is_waiting_for_manual_advance(NLTrain const* train) const;
    engine::IntrusivePointer<TrackTriggerPoint> build_previous_connection_trigger_point(NLSpecialTrack const* special_track, std::int32_t connection,
                                                                                        TrackTriggerListener* listener, double distance);
    engine::IntrusivePointer<TrackTriggerPoint> build_next_connection_trigger_point(NLSpecialTrack const* special_track, std::int32_t connection,
                                                                                    TrackTriggerListener* listener, double distance);

protected:
    static bool visit_once(BlockVisits& visits, BlockNode* node, std::int32_t tag);

private:
    static engine::IntrusivePointer<TrackTriggerPoint> create_trigger_point(double position);
};

struct ScriptedState {
    std::string name;
    LampState lamp_state = LampState::off;
};

enum class ShuttleEntryState {
    idle,
    transport_counting,
    transport_finished,
    brake_trimming,
    brake_closed,
    lift_released,
    lift_driving_backward,
    lift_released_forward,
    lift_driving_forward,
    lift_stopped,
    lift_holding,
    lift_coupling,
    lift_pulling,
    lift_parked,
};

enum class ShuttlePassDirection {
    none,
    forward,
    backward,
};

enum class DropPhase {
    deciding,
    waiting_for_train,
    releasing_train,
    recovering,
    waiting_for_exit_block,
    waiting_before_drop,
    dropping,
    waiting_after_drop,
    returning_to_entry,
};

struct BlockOrderEntry {
    BlockNode* node = nullptr;
    std::int32_t order = 0;
};

struct SectionBlock {
    BlockNode* block = nullptr;
    NLSection* section = nullptr;
};

struct BlockSystem {
    std::vector<std::unique_ptr<BlockNode>> nodes;
    std::map<std::uint32_t, SectionBlock> section_blocks;

    BlockSystem() = default;
    BlockSystem(BlockSystem const&) = delete;
    BlockSystem& operator=(BlockSystem const&) = delete;
    ~BlockSystem();
    void clear();
    BlockNode* add_node(std::unique_ptr<BlockNode> node);
    void register_section(NLSection* section);
    bool position_in_block(BlockNode const* block, NLTrackPos const& position) const;
    bool train_in_block(BlockNode const* block, TrackRanges const& train_ranges) const;
    BlockNode* block_of_section(std::uint32_t section_identifier) const;
    NLSection* section_by_identifier(std::uint32_t section_identifier) const;
    std::int32_t section_identifier_by_name(std::string const& name) const;
    bool section_node_state(std::uint32_t section, SectionNodeKey key, SectionNodeValue* value);
    std::int32_t set_section_node_state(std::uint32_t section, SectionNodeKey key, std::int32_t value);
    SectionBlock* find_or_insert_section_block(NLSection& section);

private:
    SectionBlock const* find_section_block(std::uint32_t section_identifier) const;
};

}
