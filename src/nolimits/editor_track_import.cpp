#include "nolimits/editor_import_export_commands.hpp"

#include "engine/csv_helper.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/matrix.hpp"
#include "engine/text_format.hpp"
#include "engine/vector.hpp"
#include "nolimits/commands/add_element_command.hpp"
#include "nolimits/chosen_files.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/editor_import_coaster.hpp"
#include "nolimits/element_frame.hpp"
#include "nolimits/element_vertex.hpp"
#include "nolimits/element.hpp"
#include "nolimits/park.hpp"
#include "nolimits/spline_import_dialog.hpp"
#include "nolimits/track_spline_files.hpp"
#include "engine/linear_algebra.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <new>
#include <string>
#include <vector>

namespace nolimits {

namespace {

constexpr std::array<char const*, 12> VALUE_HEADERS = {"\"PosX\"",   "\"PosY\"",   "\"PosZ\"", "\"FrontX\"", "\"FrontY\"", "\"FrontZ\"",
                                                       "\"LeftX\"",  "\"LeftY\"",  "\"LeftZ\"", "\"UpX\"",    "\"UpY\"",    "\"UpZ\""};

bool normalizable(double length) {
    return !(length < engine::negligible_magnitude<double>);
}

void read_vector(engine::CSVHelper& csv, engine::Vector3<double>& vector) {
    csv.read_value(vector.x);
    csv.read_value(vector.y);
    csv.read_value(vector.z);
}

void read_rows(engine::CSVHelper& csv, std::vector<engine::Matrix4x3rm<double>>& rows, double minimum_distance,
               engine::Vector2<double> const& heartline_offset) {
    auto const shifts_heartline = heartline_offset.x != 0.0 || heartline_offset.y != 0.0;
    csv.expect_cell("\"No.\"", true);
    for (auto const* header : VALUE_HEADERS) {
        csv.read_delimiter(true);
        csv.expect_cell(header, true);
    }
    std::int32_t expected_number = 0;
    for (;;) {
        if (!csv.read_new_line(false, false)) {
            break;
        }
        if (csv.end_of_file()) {
            break;
        }
        std::int32_t number;
        csv.read_int32(number, true);
        ++expected_number;
        if (number != expected_number) {
            std::string message;
            engine::format_text(message, "Parse error in line %d: '%d' expected, '%d' found", csv.line + 1, expected_number, number);
            engine::throw_csv_helper_exception(message);
        }
        engine::Vector3<double> position;
        engine::Vector3<double> front;
        engine::Vector3<double> left;
        engine::Vector3<double> up;
        read_vector(csv, position);
        read_vector(csv, front);
        read_vector(csv, left);
        read_vector(csv, up);
        engine::Matrix4x3rm<double> row;
        row.rows[0] = {-left.x, up.x, -front.x, position.x};
        row.rows[1] = {-left.y, up.y, -front.y, position.y};
        row.rows[2] = {-left.z, up.z, -front.z, position.z};
        if (shifts_heartline) {
            row.translate_locally(heartline_offset.x, heartline_offset.y, 0.0);
        }
        if (!rows.empty()) {
            auto const& previous = rows.back();
            auto const span = engine::to_translation(row) - engine::to_translation(previous);
            auto const span_length = engine::length(span);
            if (span_length < minimum_distance) {
                continue;
            }
            if (shifts_heartline) {
                engine::Matrix4x3rm<double> inverse;
                previous.invert_similarity_into(inverse);
                auto const local_span = inverse.rotate_vector(span);
                if (span_length < minimum_distance * 5.0 && local_span.z >= minimum_distance * -0.1) {
                    continue;
                }
            }
        }
        rows.push_back(row);
    }
}

void orient_rows(std::vector<engine::Matrix4x3rm<double>>& rows) {
    auto const count = rows.size();
    for (std::size_t index = 0; index != count; ++index) {
        auto const previous_index = index == 0 ? 0 : index - 1;
        auto const next_index = index + 1 < count ? index + 1 : index;
        auto const span = engine::to_translation(rows[next_index]) - engine::to_translation(rows[previous_index]);
        auto const span_length = engine::length(span);
        engine::Vector3<double> tangent = {.x = 0.0, .y = 0.0, .z = -1.0};
        if (normalizable(span_length)) {
            auto const inverse = 1.0 / span_length;
            tangent = {.x = span.x * inverse, .y = span.y * inverse, .z = span.z * inverse};
        }
        auto& row = rows[index];
        engine::Vector3<double> const raw_up = {.x = row.rows[0][1], .y = row.rows[1][1], .z = row.rows[2][1]};
        auto const up_length = engine::length(raw_up);
        engine::Vector3<double> up = {.x = 0.0, .y = 1.0, .z = 0.0};
        if (normalizable(up_length)) {
            auto const inverse = 1.0 / up_length;
            up = {.x = raw_up.x * inverse, .y = raw_up.y * inverse, .z = raw_up.z * inverse};
        }
        row.rows[1][2] = -tangent.y;
        row.rows[2][2] = -tangent.z;
        row.rows[1][1] = up.y;
        row.rows[2][1] = up.z;
        row.rows[0][0] = -up.y * tangent.z - tangent.y * -up.z;
        row.rows[0][1] = up.x;
        row.rows[0][2] = -tangent.x;
        row.rows[1][0] = -up.z * tangent.x - tangent.z * -up.x;
        row.rows[2][0] = -up.x * tangent.y - tangent.x * -up.y;
    }
}

}

void import_track_spline(Park* park, NLCoaster* coaster) {
    static auto remembered_distance = 2.0;
    static auto remembered_spline_type = SplineImportType::editor_spline;
    engine::IntrusivePointer<SplineImportDialog> const dialog(new SplineImportDialog());
    dialog->distance = remembered_distance;
    dialog->spline_type = remembered_spline_type;
    if (dialog->run_modal() != engine::gui::DialogResult::accepted) {
        return;
    }
    engine::Vector2<double> heartline_offset;
    if (dialog->spline_type == SplineImportType::center_of_rails) {
        heartline_offset = coaster->heartline_offset(coaster->style.get());
    }
    auto const minimum_distance = std::abs(dialog->distance);
    remembered_distance = minimum_distance;
    remembered_spline_type = dialog->spline_type;
    ChosenFiles chosen;
    engine::gui::FileDialogFlag const flags{};
    auto accepted = false;
    {
        engine::FilePath directory;
        accepted = choose_existing_files("Open Track Spline File", TRACK_SPLINE_CSV_EXTENSION, TRACK_SPLINE_BROWSE_IDENTIFIER, &directory,
                                         TRACK_SPLINE_CSV_FILTER, &chosen.files, nullptr, &flags);
    }
    if (!accepted) {
        return;
    }
    auto file = engine::open_normal_file(chosen.files[0]);
    if (file == nullptr) {
        return;
    }
    engine::JobState job;
    std::vector<engine::Matrix4x3rm<double>> rows;
    try {
        engine::CSVHelper csv(&job);
        csv.open_for_reading(file.get(), true);
        read_rows(csv, rows, minimum_distance, heartline_offset);
        csv.close();
    } catch (std::exception const& exception) {
        job.add_error_formatted("CSV Read error: %s", exception.what());
        return;
    }
    if (rows.empty()) {
        return;
    }
    orient_rows(rows);
    std::vector<ElementFrame> frames;
    frames.reserve(rows.size());
    for (std::size_t index = 0; index != rows.size(); ++index) {
        ElementFrame frame;
        frame.frame = rows[index];
        frame.segment_length = 0.0;
        frame.roll = 0.0;
        frames.push_back(frame);
    }
    ElementTrackData element_data;
    build_element_track_data(frames, element_data.vertices, element_data.roll_points, dialog->distance);
    auto const command = AddElementCommand::create(park, park->coaster_index(coaster), -1, false, &element_data, false, nullptr, 0.0);
    park->execute(&job, command.get());
}

}
