#pragma once

#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/job_state.hpp"
#include "engine/matrix.hpp"
#include "nolimits/editor_tool_mode.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/track_tools.hpp"
#include "nolimits/element_frame.hpp"
#include "nolimits/element_vertex.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct Bitmap;
}

namespace nolimits {
struct CustomTrack;
struct NLVertex;
struct Editor;

struct ElementRollPoint {
    double fraction = 0;
    double accumulated_roll = 0;
    RollAngle reference_roll;
    bool strict = false;
};

struct ElementDraft;

struct ElementTrackData {
    std::vector<ElementVertex> vertices;
    std::vector<ElementRollPoint> roll_points;

    void apply_roll_points(CustomTrack& track) const;
    void assign_draft(ElementDraft const& draft);
};

void append_element_vertex(std::vector<ElementVertex>& vertices, double x, double y, double z, double weight, bool strict);

double build_element_track_data(std::vector<ElementFrame>& frames, std::vector<ElementVertex>& vertices,
                                std::vector<ElementRollPoint>& roll_points, double spacing);

struct ElementRollFrame {
    engine::Matrix4x3rm<double> frame;
    double fraction;
    bool strict;
};

struct NLCoaster;
struct NLCommand;

struct Element {
    Element();
    virtual ~Element();
    virtual void begin_edit(Editor* editor);
    virtual void end_edit(Editor* editor);

    engine::IntrusivePointer<NLCommand> held_object;
    EditorToolMode previous_tool_mode = EditorToolMode::select_modify;
    bool editing = false;
    bool previous_recording = false;

    void undo_held_command(Editor* editor);
    void add_track(Editor* editor, NLCoaster* coaster, CustomTrack* attach_track, bool keeps_selection, ElementTrackData const* data,
                   double trigger_fraction, NLCommand* trailing, bool adds_trigger_point);
};

void track_attach_frame(CustomTrack const* track, engine::Matrix4x3rm<double>& frame);

}
