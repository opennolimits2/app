#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace engine {
struct JobState;
struct XMLTagElement;
}

namespace engine::gui {
struct WindowRect {
    std::string uuid;
    float dpi_scale = 1.0f;
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t width = 0;
    std::int32_t height = 0;
};

struct RecentData {
    std::array<std::uint32_t, 11> colors{};
    std::string color_dialog_focused_identifier;
    std::vector<FilePath> folders;
    std::vector<FilePath> files;
    std::vector<WindowRect> window_rects;

    void load(JobState& job_state, FilePath const& path);
    void add(FilePath const& path, bool directory);
    void save(JobState& job_state, FilePath const& path) const;
    bool find_window_rect(std::string_view uuid, Rect& rect) const;
    void store_window_rect(std::string_view uuid, Rect const& rect);

private:
    static void add_to_list(FilePath const& path, std::vector<FilePath>& list);
    static bool is_local_or_unprefixed(FilePath const& path);
    static void load_existing_directories(XMLTagElement const* recent_data, char const* tag_name, std::string& text, std::vector<FilePath>& paths);
};

RecentData& recent_data();
}
