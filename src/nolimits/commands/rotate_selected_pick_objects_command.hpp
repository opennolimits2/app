#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/commands/extended_modify_park_command.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <typeinfo>
#include <vector>

namespace nolimits {
struct Park;
struct TrackVertexIndices;

struct RotatePickFrame {
    engine::Matrix4x3rm<double> frame;
    void* pick_object = nullptr;
};

struct RotateSelectedPickObjectsCommand : ExtendedModifyParkCommand {
    static engine::IntrusivePointer<NLCommand> create(Park* park, engine::Vector3<double> const* axis,
                                                    engine::Vector3<double> const* pivot, std::uint32_t const* shortcut_mask);

    engine::Vector3<double> axis;
    engine::Vector3<double> pivot;
    std::vector<RotatePickFrame> frames;
    std::vector<engine::IntrusivePointer<engine::RefObject>> undo_mementos;
    std::vector<engine::IntrusivePointer<engine::RefObject>> redo_mementos;
    std::int32_t layer_mask = 0;
    bool first_execution = false;
    bool axis_aligned = false;

    RotateSelectedPickObjectsCommand(Park* owner, engine::Vector3<double> const* new_axis, engine::Vector3<double> const* new_pivot,
                                       std::int32_t const* new_layer_mask);
    ~RotateSelectedPickObjectsCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    void start_modifying() override;
    void modify_to(double angle) override;
    void stop_modifying() override;
    bool collect_roll_point(std::vector<TrackVertexIndices>* tracks, void* object, std::int64_t index);
    bool collect_special_track(void* object, std::int64_t index);
    bool collect_other(void* object, std::int64_t index);
    bool collect_vertex(std::vector<TrackVertexIndices>* tracks, void* object, std::int64_t index);
};

}
