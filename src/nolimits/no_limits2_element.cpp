#include "nolimits/no_limits2_element.hpp"

#include "engine/embedded_bitmap.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/matrix.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/add_element_dialog.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_element_commands.hpp"
#include "nolimits/element.hpp"
#include "nolimits/element_browser.hpp"
#include "nolimits/element_draft.hpp"
#include "nolimits/element_vertex.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/track_vertex.hpp"

#include <cmath>
#include <cstddef>
#include <cstdlib>

namespace nolimits {
void NoLimits2Element::add_roll_point_at(CustomTrack const* track, double position, double fraction, bool strict) {
    auto const coord = track->step_coord_from_vertex_span_position(position);
    engine::Matrix4x3rm<double> frame;
    track->matrix_at(TrackTrace::heartline, coord, true, frame);
    add_roll_point(&frame, fraction, strict);
}

NoLimits2Element::~NoLimits2Element() = default;

namespace {
constexpr auto ORTHOGONALITY_TOLERANCE = 0.01;
}

bool NoLimits2Element::load(engine::JobState* job, engine::FilePath const* path) {
    preview_image.reset();
    name.clear();
    track_data.vertices.clear();
    track_data.roll_frames.clear();
    engine::XMLDocumentScope document_scope;
    auto& document = document_scope.document;
    auto const file = job->open_file(*path, false);
    if (file == nullptr) {
        return false;
    }
    engine::ErrorObjectReference error;
    error = document.load(file.get());
    if (error != nullptr) {
        job->add_error_object("Cannot open Element file", error);
        return false;
    }
    engine::XMLTagElement* element_tag = nullptr;
    if (document.root != nullptr && document.root->name == "root") {
        auto elements = document.root->tag_elements("element");
        element_tag = elements.next();
    }
    if (element_tag == nullptr) {
        job->add_error("Cannot open Element file. File is not an Element file");
        return false;
    }
    auto descriptions = element_tag->tag_elements("description");
    if (auto* const description_tag = descriptions.next()) {
        description_tag->get_text(name);
    } else {
        name.clear();
    }
    auto vertex_tags = element_tag->tag_elements("vertex");
    while (auto* const vertex_tag = vertex_tags.next()) {
        double x = 0.0;
        double y = 0.0;
        double z = 0.0;
        double weight = 1.0;
        bool strict = false;
        vertex_tag->get_tag_double("x", x);
        vertex_tag->get_tag_double("y", y);
        vertex_tag->get_tag_double("z", z);
        vertex_tag->get_tag_double("w", weight);
        vertex_tag->get_tag_bool("strict", strict);
        append_element_vertex(track_data.vertices, x, y, z, weight, strict);
    }
    auto roll_tags = element_tag->tag_elements("roll");
    while (auto* const roll_tag = roll_tags.next()) {
        double rx = 0.0;
        double ry = 0.0;
        double rz = 0.0;
        double ux = 0.0;
        double uy = 0.0;
        double uz = 0.0;
        double coord = -1.0;
        bool strict = false;
        roll_tag->get_tag_double("ux", ux);
        roll_tag->get_tag_double("uy", uy);
        roll_tag->get_tag_double("uz", uz);
        roll_tag->get_tag_double("rx", rx);
        roll_tag->get_tag_double("ry", ry);
        roll_tag->get_tag_double("rz", rz);
        roll_tag->get_tag_bool("strict", strict);
        roll_tag->get_tag_double("coord", coord);
        if (coord < 0.0) {
            continue;
        }
        if (!(coord <= 1.0)) {
            continue;
        }
        auto const up_gap = std::abs(std::sqrt(uz * uz + (ux * ux + uy * uy)) + -1.0);
        if (!(up_gap < ORTHOGONALITY_TOLERANCE)) {
            continue;
        }
        auto const right_gap = std::abs(std::sqrt(rz * rz + (rx * rx + ry * ry)) + -1.0);
        auto const dot = std::abs(uz * rz + (ux * rx + uy * ry));
        if (!(right_gap < ORTHOGONALITY_TOLERANCE && dot < ORTHOGONALITY_TOLERANCE)) {
            continue;
        }
        auto const cross_x = ry * uz + uy * -rz;
        auto const cross_y = rz * ux + uz * -rx;
        auto const cross_z = rx * uy + ux * -ry;
        auto const cross_length = std::sqrt(cross_z * cross_z + (cross_x * cross_x + cross_y * cross_y));
        auto normal_x = 0.0;
        auto normal_y = 0.0;
        auto normal_z = 0.0;
        if (!(cross_length < engine::negligible_magnitude<double>)) {
            auto const inverse = 1.0 / cross_length;
            normal_x = cross_x * inverse;
            normal_y = cross_y * inverse;
            normal_z = cross_z * inverse;
        }
        ElementRollFrame roll_frame;
        roll_frame.frame.rows[0] = {rx, ux, normal_x, 0.0};
        roll_frame.frame.rows[1] = {ry, uy, normal_y, 0.0};
        roll_frame.frame.rows[2] = {rz, uz, normal_z, 0.0};
        roll_frame.fraction = coord;
        roll_frame.strict = strict;
        track_data.roll_frames.push_back(roll_frame);
    }
    preview_image = engine::load_embedded_bitmap(*job, element_tag, "previewimage");
    return true;
}

void NoLimits2Element::add_vertex(NLVertex const* vertex) {
    append_element_vertex(track_data.vertices, vertex->position.x, vertex->position.y, vertex->position.z, vertex->weight, vertex->strict);
}

void NoLimits2Element::add_roll_point(engine::Matrix4x3rm<double> const* frame, double fraction, bool strict) {
    auto const stored_fraction = fraction > 0.0 ? std::fmin(fraction, 1.0) : 0.0;
    ElementRollFrame roll_frame;
    for (std::size_t row = 0; row != 3; ++row) {
        roll_frame.frame.rows[row] = {frame->rows[row][0], frame->rows[row][1], frame->rows[row][2], 0.0};
    }
    roll_frame.fraction = stored_fraction;
    roll_frame.strict = strict;
    track_data.roll_frames.push_back(roll_frame);
}

void NoLimits2Element::finish_track(double heading, bool at_track_start, bool at_track_end) {
    auto& vertices = track_data.vertices;
    if (vertices.empty()) {
        return;
    }
    auto const count = vertices.size();
    auto const origin = vertices.front().position;
    vertices.front().position.x = 0.0;
    vertices.front().position.y = 0.0;
    vertices.front().position.z = 0.0;
    for (std::size_t index = 1; index < count; ++index) {
        vertices[index].position.x = vertices[index].position.x - origin.x;
        vertices[index].position.y = vertices[index].position.y - origin.y;
        vertices[index].position.z = vertices[index].position.z - origin.z;
    }
    engine::Matrix4x3rm<double> rotation;
    rotation.set_rotation_around_y(heading);
    for (auto& vertex : vertices) {
        auto const moved = rotation.transform_point({.x = vertex.position.x, .y = vertex.position.y, .z = vertex.position.z});
        vertex.position.x = moved.x;
        vertex.position.y = moved.y;
        vertex.position.z = moved.z;
    }
    for (auto& roll : track_data.roll_frames) {
        roll.frame = rotation * roll.frame;
    }
    if (at_track_start) {
        vertices.front().strict = true;
    }
    if (at_track_end) {
        vertices[count - 1].strict = true;
    }
}

bool NoLimits2Element::save(engine::JobState* job, engine::FilePath const* path) {
    engine::XMLDocumentScope document_scope;
    auto& document = document_scope.document;
    engine::ErrorObjectReference error;
    auto const file = engine::open_normal_file(*path);
    if (file == nullptr) {
        return true;
    }
    document.latin1 = false;
    auto* const element_tag = document.create_root("root")->add_tag_element("element");
    element_tag->add_tag_element("description")->add_text(name);
    if (preview_image != nullptr) {
        if (!engine::save_embedded_bitmap(*job, preview_image.get(), "previewimage", element_tag)) {
            return false;
        }
    }
    for (auto const& vertex : track_data.vertices) {
        auto* const vertex_tag = element_tag->add_tag_element("vertex");
        vertex_tag->add_tag_with_double("x", vertex.position.x);
        vertex_tag->add_tag_with_double("y", vertex.position.y);
        vertex_tag->add_tag_with_double("z", vertex.position.z);
        if (vertex.position.w != 1.0) {
            vertex_tag->add_tag_with_double("w", vertex.position.w);
        }
        if (vertex.strict) {
            vertex_tag->add_tag_with_bool("strict", true);
        }
    }
    for (auto const& roll : track_data.roll_frames) {
        auto* const roll_tag = element_tag->add_tag_element("roll");
        auto const& rows = roll.frame.rows;
        roll_tag->add_tag_with_double("ux", rows[0][1]);
        roll_tag->add_tag_with_double("uy", rows[1][1]);
        roll_tag->add_tag_with_double("uz", rows[2][1]);
        roll_tag->add_tag_with_double("rx", rows[0][0]);
        roll_tag->add_tag_with_double("ry", rows[1][0]);
        roll_tag->add_tag_with_double("rz", rows[2][0]);
        roll_tag->add_tag_with_double("coord", roll.fraction);
        if (roll.strict) {
            roll_tag->add_tag_with_bool("strict", true);
        }
    }
    document.format("  ");
    error = document.save(file.get());
    if (error != nullptr) {
        job->add_error_object("Cannot save Element file", error);
        return false;
    }
    MultiBrowserDialog* browser;
    {
        auto const base = park_file_path();
        browser = open_element_browser("Park Base", base, true);
    }
    browser->add_recent_path(*path);
    return true;
}

void NoLimits2Element::add_to_editor(Editor* editor) {
    if (editor == nullptr || editor->park == nullptr) {
        return;
    }
    auto coaster = editor->retain_coaster();
    if (coaster.get() == nullptr) {
        return;
    }
    if (track_data.vertices.size() < 2) {
        return;
    }
    engine::IntrusivePointer<engine::RefObject> dialog_reference(static_cast<engine::RefObject*>(create_add_element_dialog()));
    auto* const dialog = static_cast<AddElementDialog*>(dialog_reference.get());
    if (dialog->run_modal() != engine::gui::DialogResult::accepted) {
        return;
    }
    auto* const attach_track = coaster->selected_standard_track_end_vertex();
    engine::Matrix4x3rm<double> placement;
    track_attach_frame(attach_track, placement);
    ElementDraft draft;
    ElementTrackData data;
    draft.vertices = track_data.vertices;
    draft.roll_frames = track_data.roll_frames;
    draft.transform_element_draft(dialog->mirror, placement, dialog->full_orientation, dialog->reverse, dialog->scale);
    data.assign_draft(draft);
    if (attach_track == nullptr) {
        coaster->recenter_element_data(data);
    }
    begin_edit(editor);
    add_track(editor, coaster.get(), attach_track, 0, &data, 0.0, nullptr, 0);
    end_edit(editor);
}
}
