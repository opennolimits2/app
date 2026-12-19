#include "nolimits/editor_import_export_commands.hpp"

#include "engine/calendar_time.hpp"
#include "engine/csv_helper.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/matrix.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/spline_export_dialog.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/track_handle.hpp"
#include "nolimits/track_segmentation.hpp"
#include "nolimits/track_spline_files.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <new>
#include <string>
#include <vector>

namespace nolimits {
namespace {
constexpr std::int32_t INDEX_WIDTH = 13;
constexpr std::int32_t VALUE_WIDTH = 17;
constexpr std::int32_t VALUE_PRECISION = 4;

void write_section_values(engine::CSVHelper& csv, double first, double second, double third) {
    csv.write_text(" ");
    csv.write_double(first, VALUE_WIDTH, true, VALUE_PRECISION);
    csv.write_text(" ");
    csv.write_double(second, VALUE_WIDTH, true, VALUE_PRECISION);
    csv.write_text(" ");
    csv.write_double(third, VALUE_WIDTH, true, VALUE_PRECISION);
}

void write_section_export(engine::CSVHelper& csv, Park* park, NLCoaster* coaster, Track const& track, TrackTrace trace_index) {
    engine::FilePath file_name;
    std::string text;
    auto const closed = track.is_closed_circuit();
    auto minimum_start = 0.0;
    auto track_length = 0.0;
    auto& sections = track.segmentation()->sections;
    if (closed) {
        track_length = track.trace_length(trace_index);
        auto const section_count = static_cast<std::int32_t>(sections.size());
        if (section_count >= 1) {
            for (std::uint32_t position = 0; position != static_cast<std::uint32_t>(section_count); ++position) {
                auto const start = sections[position]->start_distance(trace_index);
                if (start < minimum_start || position == 0) {
                    minimum_start = start;
                }
            }
        }
    }
    csv.write_text("# nolimits file:       ");
    auto const& park_file = park->park_file();
    if (!park_file.text.empty()) {
        park_file.get_file_name(file_name.text);
        file_name.get_text(text);
        csv.write_text(text.c_str());
    }
    csv.write_text("\r\n");
    csv.write_text("# working directory:   ");
    auto has_directory = false;
    {
        auto const base = park_file_path();
        has_directory = !base.text.empty();
    }
    if (has_directory) {
        auto const base = park_file_path();
        base.get_text(text);
        csv.write_text(text.c_str());
    }
    csv.write_text("\r\n");
    csv.write_text("# current date:        ");
    engine::CalendarTime time;
    time.set_to_current_time();
    csv.write_int32(time.year, 4, false);
    csv.write_text("-");
    csv.write_int32(time.month, 2, false);
    csv.write_text("-");
    csv.write_int32(time.day, 2, false);
    csv.write_text(" ");
    csv.write_int32(time.hour, 2, false);
    csv.write_text(":");
    csv.write_int32(time.minute, 2, false);
    csv.write_text(":");
    csv.write_int32(time.second, 2, false);
    csv.write_text("\r\n");
    csv.write_text("# park:                ");
    if (!park_file.text.empty()) {
        park_file.get_file_name(file_name.text);
        file_name.remove_extension();
        file_name.get_text(text);
        csv.write_text(text.c_str());
    }
    csv.write_text("\r\n");
    csv.write_text("# coaster:             ");
    csv.write_text(coaster->name().c_str());
    csv.write_text("\r\n");
    csv.write_line("#");
    csv.write_line("#  1: Nr");
    csv.write_line("#  2: track segment start in m");
    csv.write_line("#  3: track segment end in m");
    csv.write_line("#  4: transport device speed in m/s");
    csv.write_line("#  5: transport device acceleration in m/s^2");
    csv.write_line("#  6: transport device deceleration in m/s^2");
    csv.write_line("#  7: brake device speed limit in m/s");
    csv.write_line("#  8: brake device deceleration in m/s^2");
    csv.write_line("#  9: brake device hysteresis in m/s");
    csv.write_line("#");
    csv.write_line("#           1                 2                 3                 4                 5                 6                 7                 8                 9");
    csv.write_line("#           Nr                track_start       track_end         transport_speed   transport_acc     transport_dec     brake_speed       brake_dec         brak_hyst");
    auto const section_total = static_cast<std::int32_t>(sections.size());
    auto const section_limit = section_total > 0 ? static_cast<std::uint32_t>(section_total) : 0u;
    for (std::uint64_t index = 0; index != section_limit; ++index) {
        auto* const section = sections[index];
        auto start = section->start_distance(trace_index);
        auto end = section->end_distance(trace_index);
        if (closed) {
            end += !(end <= start) ? -0.0 : track_length;
            if (minimum_start > 0.0) {
                start -= minimum_start;
                end -= minimum_start;
            }
        }
        csv.write_int32(static_cast<std::int32_t>(index) + 1, INDEX_WIDTH, true);
        csv.write_text(" ");
        csv.write_double(start, 22, true, VALUE_PRECISION);
        csv.write_text(" ");
        csv.write_double(end, VALUE_WIDTH, true, VALUE_PRECISION);
        auto const type = section->settings.type;
        auto const& settings = section->settings;
        auto writes_transport_values = false;
        if (type == SectionType::transport) {
            writes_transport_values = true;
        } else if (type == SectionType::station || type == SectionType::brake || type == SectionType::storage) {
            writes_transport_values = settings.transport_enabled;
        }
        if (writes_transport_values) {
            write_section_values(csv, settings.transport_speed, settings.transport_acceleration, settings.transport_deceleration);
        } else {
            csv.write_text("            NaN               NaN               NaN   ");
        }
        if (type == SectionType::brake || type == SectionType::station) {
            write_section_values(csv, settings.trim_speed, settings.brake_deceleration, settings.trim_speed_tolerance);
        } else {
            csv.write_text("            NaN               NaN               NaN");
        }
        csv.write_text("\r\n");
    }
}

void write_sampled_export(engine::CSVHelper& csv, Track const& track, double step, TrackTrace trace_index, double total_length,
                          TrackExportTable export_type) {
    csv.write_text("\"No.\"");
    if (export_type == TrackExportTable::speed) {
        csv.write_delimiter();
        csv.write_text("\"Dist\"");
        csv.write_delimiter();
        csv.write_text("\"Speed\"");
    } else {
        csv.write_delimiter();
        csv.write_text("\"PosX\"");
        csv.write_delimiter();
        csv.write_text("\"PosY\"");
        csv.write_delimiter();
        csv.write_text("\"PosZ\"");
        csv.write_delimiter();
        csv.write_text("\"FrontX\"");
        csv.write_delimiter();
        csv.write_text("\"FrontY\"");
        csv.write_delimiter();
        csv.write_text("\"FrontZ\"");
        csv.write_delimiter();
        csv.write_text("\"LeftX\"");
        csv.write_delimiter();
        csv.write_text("\"LeftY\"");
        csv.write_delimiter();
        csv.write_text("\"LeftZ\"");
        csv.write_delimiter();
        csv.write_text("\"UpX\"");
        csv.write_delimiter();
        csv.write_text("\"UpY\"");
        csv.write_delimiter();
        csv.write_text("\"UpZ\"");
    }
    if (!(total_length >= 0.0)) {
        return;
    }
    engine::Matrix4x3rm<double> frame;
    auto distance = 0.0;
    std::int32_t number = 1;
    for (;;) {
        csv.write_text("\r\n");
        csv.write_int32(number, 1, false);
        auto const coord = track.step_coord_from_distance(trace_index, distance);
        track.frame_at(trace_index, coord, true, frame);
        if (export_type == TrackExportTable::speed) {
            auto const speed = track.base_track->speed_at(coord);
            csv.write_number(distance);
            csv.write_number(speed);
        } else {
            auto const& rows = frame.rows;
            csv.write_number(rows[0][3]);
            csv.write_number(rows[1][3]);
            csv.write_number(rows[2][3]);
            csv.write_number(-rows[0][2]);
            csv.write_number(-rows[1][2]);
            csv.write_number(-rows[2][2]);
            csv.write_number(-rows[0][0]);
            csv.write_number(-rows[1][0]);
            csv.write_number(-rows[2][0]);
            csv.write_number(rows[0][1]);
            csv.write_number(rows[1][1]);
            csv.write_number(rows[2][1]);
        }
        if (distance == total_length) {
            return;
        }
        distance += step;
        if (!(distance < total_length)) {
            distance = total_length;
            if (track.is_closed_circuit()) {
                return;
            }
        }
        ++number;
    }
}
}

void export_track_data(Park* park, NLCoaster* coaster, TrackExportTable export_table) {
    if (static_cast<std::int32_t>(coaster->tracks.size()) < 1) {
        return;
    }
    static auto remembered_distance = 0.5;
    engine::IntrusivePointer<SplineExportDialog> const dialog(new SplineExportDialog(export_table));
    dialog->distance = remembered_distance;
    if (dialog->run_modal() != engine::gui::DialogResult::accepted) {
        return;
    }
    auto const step = std::abs(dialog->distance);
    remembered_distance = step;
    auto const trace_index = dialog->spline_type != SplineExportType::editor_spline ? TrackTrace::center : TrackTrace::heartline;
    auto const all_tracks = dialog->tracks == SplineExportTracks::all;
    std::string default_name = coaster->name();
    if (default_name.empty() || !engine::FilePath::is_valid_file_name(default_name)) {
        default_name = "track";
    }
    auto const* const extension = export_table == TrackExportTable::section ? ".txt" : TRACK_SPLINE_CSV_EXTENSION;
    engine::FilePath default_path(default_name);
    default_path.append(extension);
    engine::FilePath chosen_path;
    auto accepted = false;
    if (export_table == TrackExportTable::section) {
        accepted = choose_file("Save Track Section File", extension, TRACK_SPLINE_BROWSE_IDENTIFIER, &default_path, "Text file (*.txt)|*.txt||", &chosen_path, nullptr);
    } else if (export_table == TrackExportTable::speed) {
        accepted = choose_file("Save Track Speed File", extension, TRACK_SPLINE_BROWSE_IDENTIFIER, &default_path, TRACK_SPLINE_CSV_FILTER, &chosen_path, nullptr);
    } else {
        accepted = choose_file("Save Track Spline File", extension, TRACK_SPLINE_BROWSE_IDENTIFIER, &default_path, TRACK_SPLINE_CSV_FILTER, &chosen_path, nullptr);
    }
    if (!accepted || chosen_path.text.empty()) {
        return;
    }
    std::vector<Track> tracks;
    if (all_tracks) {
        tracks = coaster->tracks;
        std::sort(tracks.begin(), tracks.end(), [trace_index](Track const& first, Track const& second) {
            auto const first_is_custom = first.custom_track() != nullptr;
            if (first_is_custom != (second.custom_track() != nullptr)) {
                return first_is_custom;
            }
            return first.trace_length(trace_index) > second.trace_length(trace_index);
        });
    } else {
        std::size_t longest_index = 0;
        auto longest_length = 0.0;
        auto found_longest = false;
        for (std::size_t index = 0; index != coaster->tracks.size(); ++index) {
            auto const length = coaster->tracks[index].trace_length(trace_index);
            if (length > longest_length || !found_longest) {
                longest_index = index;
                longest_length = length;
                found_longest = true;
            }
        }
        tracks.push_back(coaster->tracks[longest_index]);
    }
    for (std::size_t index = 0; index != tracks.size(); ++index) {
        auto const& track = tracks[index];
        auto const total_length = track.trace_length(trace_index);
        engine::FilePath file_path;
        file_path.assign(chosen_path);
        if (tracks.size() != 1 && index != 0) {
            auto const file_extension = file_path.extension();
            file_path.remove_extension();
            std::string special_track_name;
            auto const* const special_track = track.special_track();
            if (special_track != nullptr) {
                special_track_name = special_track->name();
            }
            if (!special_track_name.empty() && !engine::FilePath::is_valid_file_name(special_track_name)) {
                special_track_name.clear();
            }
            file_path.append(("_track" + std::to_string(index + 1)).c_str());
            if (!special_track_name.empty()) {
                file_path.append("_");
                file_path.append(special_track_name.c_str());
            }
            file_path.append(file_extension.c_str());
        }
        auto file = engine::open_normal_file(file_path);
        if (file == nullptr) {
            continue;
        }
        engine::JobState job;
        engine::CSVHelper csv(&job);
        csv.open_for_writing(file.get(), true);
        try {
            if (export_table == TrackExportTable::section) {
                write_section_export(csv, park, coaster, track, trace_index);
            } else {
                write_sampled_export(csv, track, step, trace_index, total_length, export_table);
            }
            csv.close();
        } catch (std::exception const& exception) {
            job.add_error_formatted("CSV Write error: %s", exception.what());
        }
    }
}
}
