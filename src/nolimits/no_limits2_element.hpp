#pragma once

#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/matrix.hpp"
#include "nolimits/element.hpp"
#include "nolimits/element_draft.hpp"
#include "nolimits/park_file.hpp"

#include <string>

namespace engine {
struct Bitmap;
}

namespace nolimits {
struct NLVertex;
struct Editor;
struct ElementDraft;

struct NoLimits2Element : Element {
    ~NoLimits2Element() override;

    std::string name;
    ElementDraft track_data;
    engine::IntrusivePointer<engine::Bitmap> preview_image;

    bool load(engine::JobState* job, engine::FilePath const* path);
    void add_to_editor(Editor* editor);
    void add_vertex(NLVertex const* vertex);
    void add_roll_point(engine::Matrix4x3rm<double> const* frame, double fraction, bool strict);
    void add_roll_point_at(CustomTrack const* track, double position, double fraction, bool strict);
    void finish_track(double heading, bool at_track_start, bool at_track_end);
    bool save(engine::JobState* job, engine::FilePath const* path);
};
}
