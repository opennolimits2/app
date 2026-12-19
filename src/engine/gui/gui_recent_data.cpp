#include "engine/gui/gui_recent_data.hpp"

#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/job_state.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "engine/xml.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::gui {

namespace {

constexpr std::size_t RECENT_LIMIT = 20;

}

void RecentData::add_to_list(FilePath const& path, std::vector<FilePath>& list) {
    auto const match = std::find_if(list.begin(), list.end(), [&](FilePath const& candidate) { return candidate.text == path.text; });
    if (match != list.end()) {
        list.erase(match);
    }
    while (list.size() >= RECENT_LIMIT) {
        list.pop_back();
    }
    list.insert(list.begin(), path);
}

bool RecentData::is_local_or_unprefixed(FilePath const& path) {
    return path.text[0] == '/' || path.protocol_separator() == -1;
}

void RecentData::load_existing_directories(XMLTagElement const* recent_data, char const* tag_name, std::string& text, std::vector<FilePath>& paths) {
    auto iterator = recent_data->tag_elements(tag_name);
    std::int32_t count = 0;
    while (auto* element = iterator.next()) {
        if (!element->get_attribute("path", text)) {
            continue;
        }
        if (count == 20) {
            return;
        }
        FilePath candidate(text);
        if (File::path_exists(candidate) && File::path_is_directory(candidate)) {
            paths.push_back(candidate);
            ++count;
        }
    }
}

void RecentData::load(JobState& job_state, FilePath const& path) {
    XMLDocument document;
    auto not_found = false;
    folders.clear();
    files.clear();
    window_rects.clear();
    colors.fill(0xffffffffu);
    auto error = document.load_with_fallback(job_state, path, not_found, nullptr);
    if (error != nullptr) {
        if (!not_found) {
            job_state.add_load_error(error);
        }
        error.reset();
        return;
    }
    auto const* root = document.root.get();
    if (root == nullptr) {
        return;
    }
    auto const* recent_data = root->name == "root" ? root->find_tag_element("recentdata") : nullptr;
    if (recent_data == nullptr) {
        return;
    }
    auto color_iterator = recent_data->tag_elements("color");
    std::int32_t color_count = 0;
    std::uint32_t color = 0;
    while (auto* element = color_iterator.next()) {
        if (!element->get_uint32_attribute("value", color)) {
            continue;
        }
        if (color_count == static_cast<std::int32_t>(colors.size())) {
            break;
        }
        colors[static_cast<std::size_t>(color_count)] = color;
        ++color_count;
    }
    std::string text;
    load_existing_directories(recent_data, "file", text, files);
    load_existing_directories(recent_data, "folder", text, folders);
    auto rect_iterator = recent_data->tag_elements("windowrect");
    while (auto* element = rect_iterator.next()) {
        WindowRect rect;
        double dpi_scale = 0.0;
        if (!element->get_attribute("uuid", rect.uuid) || !element->get_int32_attribute("x", rect.x) ||
            !element->get_int32_attribute("y", rect.y) || !element->get_int32_attribute("w", rect.width) ||
            !element->get_int32_attribute("h", rect.height) || !element->get_double_attribute("dpiscale", dpi_scale)) {
            continue;
        }
        rect.dpi_scale = std::isnan(dpi_scale) ? 1.0f : std::clamp(static_cast<float>(dpi_scale), 1.0f, 1000.0f);
        window_rects.push_back(rect);
    }
}

void RecentData::save(JobState& job_state, FilePath const& path) const {
    XMLDocument document;
    auto* recent_data = document.create_root("root")->add_tag_element("recentdata");
    for (auto const color : colors) {
        recent_data->add_tag_element("color")->add_uint32_attribute("value", color);
    }
    for (auto const& file : files) {
        recent_data->add_tag_element("file")->add_attribute("path", file.text);
    }
    for (auto const& folder : folders) {
        recent_data->add_tag_element("folder")->add_attribute("path", folder.text);
    }
    for (auto const& rect : window_rects) {
        auto* const element = recent_data->add_tag_element("windowrect");
        element->add_attribute("uuid", rect.uuid);
        element->add_int32_attribute("x", rect.x);
        element->add_int32_attribute("y", rect.y);
        element->add_int32_attribute("w", rect.width);
        element->add_int32_attribute("h", rect.height);
        element->add_double_attribute("dpiscale", rect.dpi_scale);
    }
    document.save_with_backup(job_state, path, nullptr);
}

void RecentData::add(FilePath const& path, bool directory) {
    if (directory) {
        if (is_local_or_unprefixed(path)) {
            add_to_list(path, folders);
        }
        return;
    }
    add_to_list(path, files);
    auto parent = path;
    parent.reduce_to_directory();
    if (!parent.text.empty() && File::path_exists(parent) && is_local_or_unprefixed(parent)) {
        add_to_list(parent, folders);
    }
}

bool RecentData::find_window_rect(std::string_view uuid, Rect& rect) const {
    auto const current_scale = scale();
    auto const stored = std::find_if(window_rects.begin(), window_rects.end(), [&](WindowRect const& candidate) { return candidate.uuid == uuid; });
    if (stored == window_rects.end()) {
        return false;
    }
    rect = {.x = stored->x, .y = stored->y, .width = stored->width, .height = stored->height};
    if (stored->dpi_scale == current_scale) {
        return true;
    }
    auto const factor = current_scale / stored->dpi_scale;
    auto const rounded = [factor](std::int32_t value) { return static_cast<std::int32_t>(std::round(static_cast<float>(value) * factor)); };
    rect = {.x = rounded(rect.x), .y = rounded(rect.y), .width = std::max(rounded(rect.width), 1), .height = std::max(rounded(rect.height), 1)};
    return true;
}

void RecentData::store_window_rect(std::string_view uuid, Rect const& rect) {
    auto stored = std::find_if(window_rects.begin(), window_rects.end(), [&](WindowRect const& candidate) { return candidate.uuid == uuid; });
    if (stored == window_rects.end()) {
        stored = window_rects.insert(window_rects.end(), WindowRect{.uuid = std::string(uuid)});
    }
    stored->dpi_scale = scale();
    stored->x = rect.x;
    stored->y = rect.y;
    stored->width = rect.width;
    stored->height = rect.height;
}

RecentData& recent_data() {
    auto* state = GuiState::instance();
    if (state == nullptr) {
        throw_runtime_exception("gui not init");
    }
    return state->recent_data;
}

}
