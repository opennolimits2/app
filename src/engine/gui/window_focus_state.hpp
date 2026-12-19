#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/partial_texture.hpp"
#include "engine/vector.hpp"

#include <cstdint>
#include <vector>

namespace engine::gui {
struct WindowFocusState {
    std::vector<CountedPartialTexture> textures;
    std::vector<std::int32_t> column_widths;
    std::vector<std::int32_t> row_heights;
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::uint8_t texture_filter = 0xa;
    TextureFlag texture_flags = {};
    bool textures_released = false;
    bool bordered = false;

    WindowFocusState() = default;
    WindowFocusState(WindowFocusState const&) = delete;
    WindowFocusState& operator=(WindowFocusState const&) = delete;
    ~WindowFocusState();
    void release_textures();
    void restore_textures();
    void clear();
    void rebuild(std::uint32_t const* pixels, std::int32_t new_width, std::int32_t new_height, bool linear_filtering, bool with_border);
    void update(std::uint32_t const* pixels, std::int32_t x, std::int32_t y, std::int32_t update_width, std::int32_t update_height);

private:
    struct UploadArea {
        std::int32_t source = 0;
        std::int32_t offset = 0;
        std::int32_t end = 0;
        std::int32_t count = 0;
    };

    static UploadArea upload_area(std::int32_t start, std::int32_t limit, std::int32_t tile_start, std::int32_t tile_end);
    static void compute_tile_sizes(std::int32_t preferred_size, std::int32_t maximum_size, std::int32_t length, bool with_border,
                                   std::vector<std::int32_t>* sizes);
};
}
