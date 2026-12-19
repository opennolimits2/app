#include "nolimits/editor_snap.hpp"

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/scalar_math.hpp"
#include "engine/text_format.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/count_selected_pick_object_iterator.hpp"
#include "nolimits/edit_view.hpp"
#include "nolimits/editor_menu.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/park.hpp"
#include "nolimits/pick_object_iterator.hpp"
#include "nolimits/section.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_template.hpp"
#include "nolimits/supports.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <string>

namespace nolimits {
namespace {
constexpr auto MINIMUM_RESOLUTION = 0x1p-22;
constexpr auto NEGATIVE_HALF = -0x1.ffffffffffffcp-2;
constexpr auto CURSOR_PRECISION = 0.006;
constexpr auto BEAM_PRECISION = 0.001;
constexpr std::uint64_t UNIT_BUFFER_SIZE = 0x14;

}

namespace {

void append_detail(std::string& selection_text, std::string const& detail_text) {
    if (!selection_text.empty()) {
        selection_text.push_back(' ');
    }
    selection_text.append(detail_text.data(), detail_text.size());
}

}

void Support::describe_pick_object(std::string& selection_text, std::string& detail_text) {
    auto const* const beam = query_as_beam();
    if (beam == nullptr) {
        return;
    }
    engine::Vector3<float> start;
    engine::Vector3<float> end;
    SupportBeamFrames frames;
    engine::Vector3<float> raw_start;
    engine::Vector3<float> raw_end;
    beam->end_positions(start, end, &frames, &raw_start, &raw_end);
    auto const beam_length = static_cast<double>(engine::distance(start, end));
    std::array<char, 0x14> beam_text;
    unit_system().get()->format_value(UNIT_BUFFER_SIZE, beam_length, BEAM_PRECISION, beam_text.data());
    auto const node_length = static_cast<double>(engine::distance(raw_start, raw_end));
    if (std::fabs(node_length - beam_length) < 0.001) {
        engine::format_text(detail_text, "[Beam Length: %s]", beam_text.data());
    } else {
        std::array<char, 0x14> node_text;
        unit_system().get()->format_value(UNIT_BUFFER_SIZE, node_length, BEAM_PRECISION, node_text.data());
        engine::format_text(detail_text, "[Beam Length: %s / Node-to-Node Length: %s]", beam_text.data(), node_text.data());
    }
    append_detail(selection_text, detail_text);
}

void UnitSystem::format_value(std::uint64_t buffer_size, double value, double precision, char* buffer) {
    auto const resolution = length_to_unit(precision);
    if (!(resolution >= MINIMUM_RESOLUTION)) {
        if (static_cast<std::uint32_t>(buffer_size) != 0) {
            *buffer = 0;
        }
        return;
    }
    auto const digits = static_cast<std::int32_t>(std::ceil(std::log10(1.0 / resolution)));
    format_length(value, digits, buffer_size, buffer);
}

void EditorSnap::apply(engine::Vector3<float>* position) const {
    if (enabled == 0) {
        return;
    }
    auto const step = distance;
    if (!(step >= MINIMUM_RESOLUTION)) {
        return;
    }
    auto const snapped_axis = [step](float coordinate) {
        auto const scaled = static_cast<double>(coordinate) / step;
        auto const rounded = scaled + (scaled >= 0.0 ? 0.5 : NEGATIVE_HALF);
        auto const whole = static_cast<std::int32_t>(static_cast<std::int64_t>(rounded));
        return static_cast<double>(whole) * step;
    };
    auto const first = snapped_axis(position->x);
    auto const second = snapped_axis(position->y);
    auto const scaled_third = static_cast<double>(position->z) / step;
    auto const rounded_third = scaled_third + (scaled_third < 0.0 ? NEGATIVE_HALF : 0.5);
    auto const whole_third = static_cast<std::int32_t>(rounded_third);
    position->x = static_cast<float>(first);
    position->y = static_cast<float>(second);
    position->z = static_cast<float>(step * static_cast<double>(whole_third));
}

void EditorSnap::snap_angle(double* value) const {
    if (enabled == 0) {
        return;
    }
    auto const step = angle;
    if (!(step >= MINIMUM_RESOLUTION)) {
        return;
    }
    auto const scaled = *value / step;
    auto const rounded = scaled + (scaled >= 0.0 ? 0.5 : NEGATIVE_HALF);
    auto const whole = engine::saturating_truncation(rounded);
    *value = step * static_cast<double>(whole);
}

void EditorSnap::snap_angle_single(float* angle) const {
    if (enabled == 0) {
        return;
    }
    auto const step = this->angle;
    if (!(step >= MINIMUM_RESOLUTION)) {
        return;
    }
    auto const degrees = static_cast<float>(static_cast<double>(*angle) * 0x1.ca5dc1a63c1f8p5);
    auto const scaled = static_cast<double>(degrees) / step;
    auto const rounded = scaled + (scaled >= 0.0 ? 0.5 : NEGATIVE_HALF);
    auto const whole = engine::saturating_truncation(rounded);
    *angle = static_cast<float>(engine::radians(step * static_cast<double>(whole)));
}

void EditorSnap::snap_distance(double* distance) const {
    if (enabled == 0) {
        return;
    }
    auto const step = this->distance;
    if (!(step >= MINIMUM_RESOLUTION)) {
        return;
    }
    auto const scaled = *distance / step;
    auto const rounded = scaled + (scaled >= 0.0 ? 0.5 : NEGATIVE_HALF);
    auto const whole = engine::saturating_truncation(rounded);
    *distance = step * static_cast<double>(whole);
}

void EditorSnap::snap_position(engine::Vector3<double>* position) const {
    if (enabled == 0) {
        return;
    }
    auto const snap_coordinate = [this](double* coordinate) {
        auto const step = distance;
        if (!(step >= MINIMUM_RESOLUTION)) {
            return false;
        }
        auto const scaled = *coordinate / step;
        auto const rounded = scaled + (scaled >= 0.0 ? 0.5 : NEGATIVE_HALF);
        auto const whole = engine::saturating_truncation(rounded);
        *coordinate = step * static_cast<double>(whole);
        return true;
    };
    if (!snap_coordinate(&position->x)) {
        return;
    }
    if (!snap_coordinate(&position->y)) {
        return;
    }
    snap_coordinate(&position->z);
}

void Editor::update_mode_hint(EditorModeHint hints, std::uint64_t selected_count, bool first, NLSection* section, bool second,
                                Segment* segment, bool third, Support* pick_object) {
    if ((hints & (EditorModeHint::cursor_position | EditorModeHint::selection)) == EditorModeHint{}) {
        return;
    }
    std::string selection_text;
    std::string detail_text;
    auto* const status = obtain_status_window();
    auto const ui_scale = engine::gui::scale();
    if (has_flag(hints, EditorModeHint::selection)) {
        auto count = selected_count;
        if (count == (~0ull)) {
            CountSelectedPickObjectIterator iterator;
            if (park != nullptr) {
                park->apply_visitor(PickVisitMode::every_pick, &iterator);
            }
            count = iterator.selected_count;
        }
        auto* const coaster = this->coaster.get();
        if (!first) {
            section = nullptr;
            if (count != 0 && coaster != nullptr) {
                section = coaster->selected_segment_section();
            }
        }
        if (!second) {
            segment = nullptr;
            if (count != 0 && coaster != nullptr) {
                segment = coaster->selected_segment(nullptr);
            }
        }
        if (!third) {
            pick_object = nullptr;
            if (count != 0 && coaster != nullptr) {
                pick_object = coaster->selected_pick_object().object;
            }
        }
        char const* hint = "";
        auto label = status->find_view("editmode.label");
        if (label.get() != nullptr) {
            label->set_text(tool_names(tool_mode).text);
            hint = tool_hint(label.get());
            set_view_rect(label.get(), ui_scale);
        }
        label = status->find_view("hint.label");
        if (label.get() != nullptr) {
            set_view_rect(label.get(), ui_scale);
            auto const& override_text = hint_text;
            label->set_text(override_text.empty() ? hint : override_text.c_str());
        }
        label = status->find_view("selection.label");
        if (label.get() != nullptr) {
            selection_text.clear();
            if (count != 0) {
                char const* format = count == 1 ? "1 Selected Object" : "%zu Selected Objects";
                engine::format_text(selection_text, format, count);
            }
            if (section != nullptr && segment != nullptr) {
                auto const section_length = section->SectionOrSegment::length(TrackTrace::center);
                std::array<char, 0x14> section_text;
                unit_system().get()->format_value(UNIT_BUFFER_SIZE, section_length, CURSOR_PRECISION, section_text.data());
                auto const segment_length = segment->length(TrackTrace::center);
                if (segment_length == section_length) {
                    engine::format_text(detail_text, "[%s Section (%s)]", section->settings.type_name(), section_text.data());
                } else {
                    std::array<char, 0x14> segment_text;
                    unit_system().get()->format_value(UNIT_BUFFER_SIZE, segment_length, CURSOR_PRECISION, segment_text.data());
                    engine::format_text(detail_text, "[%s Section (%s) / Segment (%s)]", section->settings.type_name(), section_text.data(),
                                      segment_text.data());
                }
                append_detail(selection_text, detail_text);
            }
            if (pick_object != nullptr) {
                pick_object->describe_pick_object(selection_text, detail_text);
            }
            if (selection_text.empty()) {
                selection_text.assign("None Selected");
            }
            label->set_text(selection_text.c_str());
            set_view_rect(label.get(), ui_scale);
        }
    }
    if (has_flag(hints, EditorModeHint::cursor_position)) {
        auto label = status->find_view("cursorpos.label");
        if (label.get() != nullptr) {
            auto position = second_buffer_corner;
            auto const* const hover_view = this->hover_view;
            if (!has_flag(hints, EditorModeHint::unsnapped_cursor) && hover_view != nullptr && hover_view->view_mode.snap != 0) {
                EditorSnap snap;
                snap.initialize(true);
                snap.apply(&position);
            }
            std::array<char, 0x14> x_text;
            std::array<char, 0x14> y_text;
            std::array<char, 0x14> z_text;
            unit_system().get()->format_value(UNIT_BUFFER_SIZE, static_cast<double>(position.x), CURSOR_PRECISION, x_text.data());
            unit_system().get()->format_value(UNIT_BUFFER_SIZE, static_cast<double>(position.y), CURSOR_PRECISION, y_text.data());
            unit_system().get()->format_value(UNIT_BUFFER_SIZE, static_cast<double>(position.z), CURSOR_PRECISION, z_text.data());
            engine::format_text(detail_text, "Cursor: X: %s  Y: %s  Z: %s", x_text.data(), y_text.data(), z_text.data());
            if (!hovered_pick_description.empty()) {
                detail_text.append("   ");
                detail_text.append(hovered_pick_description.data(), hovered_pick_description.size());
            }
            label->set_text(detail_text.c_str());
            set_view_rect(label.get(), ui_scale);
        }
    }
    auto const padding = static_cast<std::int32_t>(ui_scale * 3.0f);
    auto const child_size = static_cast<std::int32_t>(ui_scale * 4.0f);
    auto next_x = padding;
    {
        auto border = status->find_view("editmode.border");
        if (border.get() != nullptr) {
            auto* const view = border.get();
            view->set_sized_by_children(true, child_size, child_size);
            auto const limit = static_cast<std::int32_t>(ui_scale * 120.0f);
            auto const preferred = view->preferred_size.width;
            engine::gui::Rect const area = {.x = padding, .y = view->rect.y, .width = preferred > limit ? preferred : limit, .height = view->rect.height};
            view->set_rect(&area);
            next_x = view->rect.x + view->rect.width;
        }
    }
    next_x = next_x + padding;
    {
        auto border = status->find_view("selection.border");
        if (border.get() != nullptr) {
            auto* const view = border.get();
            view->set_sized_by_children(true, child_size, child_size);
            auto const limit = static_cast<std::int32_t>(ui_scale * 100.0f);
            auto const preferred = view->preferred_size.width;
            engine::gui::Rect const area = {.x = next_x, .y = view->rect.y, .width = preferred > limit ? preferred : limit, .height = view->rect.height};
            view->set_rect(&area);
            next_x = view->rect.x + view->rect.width;
        }
    }
    next_x = next_x + padding;
    {
        auto border = status->find_view("cursorpos.border");
        if (border.get() != nullptr) {
            auto* const view = border.get();
            auto const doubled = static_cast<std::int32_t>(ui_scale + ui_scale);
            view->set_sized_by_children(true, doubled, doubled);
            auto const fixed_width = static_cast<std::int32_t>(std::ceil(ui_scale * 330.0f));
            auto const content_width = static_cast<std::int32_t>(ui_scale * 4.0f + static_cast<float>(view->preferred_size.width));
            engine::gui::Rect const area = {.x = next_x, .y = view->rect.y, .width = content_width > fixed_width ? content_width : fixed_width, .height = view->rect.height};
            view->set_rect(&area);
            next_x = view->rect.x + view->rect.width;
        }
    }
    next_x = next_x + padding;
    auto border = status->find_view("hint.border");
    if (border.get() != nullptr) {
        engine::gui::Attachment attachment;
        attachment.left = true;
        attachment.right = true;
        attachment.left_margin = next_x + padding;
        attachment.right_margin = padding;
        border->set_attachment(attachment);
    }
}
}
