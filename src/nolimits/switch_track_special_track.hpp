#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/device.hpp"
#include "nolimits/rc_sound.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_sound_slot.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_listener.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace nolimits {
struct BaseTrack;
struct CatwalkRailingFrames;
struct SpecialTrackConnection;
struct SwitchTrackStyle;
struct NLCommand;
struct SwitchTrackSpecialTrack;
struct NLSpecialTrack;

struct SwitchTrackSpecialTrack : NLSpecialTrack, TrackTriggerListener {
    explicit SwitchTrackSpecialTrack(char const* name);
    ~SwitchTrackSpecialTrack() override;
    void release_hosted_objects() override;
    std::int32_t entry_state() const override;
    std::int32_t state_count() const override;
    SwitchTrackSpecialTrack const* as_switch_track() const override;
    void build_branch_objects(engine::JobState* job_state, PathTable* table, CoasterIntern* intern) override;
    void update_selection() override;
    void update_eased_position() override;
    void apply_style(engine::JobState* job, NLCommand* preceding, CoasterStyle const* previous_style, CoasterStyle const* style) override;
    void initialize_state(engine::JobState* job) override;
    void release_sounds() override;
    void update_branch_hosted_objects() override;
    void update_sound_positions(bool forced) override;
    virtual bool is_exit_connection_track(Track const* track) const = 0;
    virtual bool is_entry_connection_track(Track const* track) const = 0;
    void bogie_passed(NLTrackTrigger const* trigger, NLTrain* train, std::int32_t gear_index, std::int32_t gear_count, std::int32_t bogie_index,
                      std::int32_t bogie_count) override;

    std::int32_t default_track = 0;
    SwitchTrackSides mirrored = SwitchTrackSides::left_and_right;
    SwitchMotion motion = SwitchMotion::shift;
    std::int8_t display_structure = 0;
    double shift_length = 0;
    engine::Vector3<double> pivot;
    double angle = 0;
    double negated_end_height_sum = 0;
    std::int32_t first_branch_index = -1;
    std::int32_t second_branch_index = -1;
    std::int32_t first_connection_index = -1;
    std::int32_t second_connection_index = -1;
    std::int32_t shared_connection_index = -1;
    std::array<SwitchSoundSlot, 4> sound_slots;
    engine::IntrusivePointer<engine::GameObject> animated_object;
    float animated_object_time_scale = 0;
    bool animated_object_reversed = false;

    void rebuild_branches(CoasterStyle const* style, bool merge);
    void apply_style_motion(engine::JobState* job, NLCommand* preceding, CoasterStyle const* previous_style, CoasterStyle const* style);
    void update_branch_frames();
    bool uses_track(Track const* track) const;
    void set_style(SwitchTrackStyle const& style);
    void request_selected_state(std::int32_t requested);
    void build_catwalk_railing(engine::JobState* job_state, PathTable* table, CoasterIntern* intern) const;
    bool catwalk_railing_frames(engine::Vector2<double> const& heartline_offset, CatwalkRailingFrames& frames) const;

private:
    static void shift_frame(engine::Matrix4x3rm<double>& frame, double offset);
    engine::Matrix4x3rm<float> heartline_connection_frame(std::vector<SpecialTrackConnection> const& connections, std::int32_t index,
                                                          engine::Vector2<double> const& heartline_offset) const;
    static engine::Matrix4x3rm<float> catwalk_frame_on_track(BaseTrack const* track, double margin, bool from_track_end,
                                                              engine::Matrix4x3rm<float> const& fallback, float fallback_shift);
};
}
