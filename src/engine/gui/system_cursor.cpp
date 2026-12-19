#include "engine/gui/system_cursor.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/renderer.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::gui {

std::vector<std::uint32_t> SystemCursor::flipped_pixels(engine::Bitmap const* bitmap) {
    auto const width = bitmap->size.width;
    auto const height = bitmap->size.height;
    auto const cursor_size = BitmapSize{.width = CURSOR_EXTENT, .height = CURSOR_EXTENT};
    IntrusivePointer<engine::Bitmap> scaled;
    engine::Bitmap* source = nullptr;
    if (width == CURSOR_EXTENT && height == CURSOR_EXTENT) {
        scaled = IntrusivePointer<engine::Bitmap>::retained(const_cast<engine::Bitmap*>(bitmap));
        source = scaled.get();
    } else {
        auto* const created = new engine::Bitmap();
        scaled = IntrusivePointer<engine::Bitmap>{created};
        source = created;
        source->set_size(cursor_size);
        bitmap->scale_into(cursor_size, true, true, source->pixels.get());
    }
    constexpr auto ROW_COUNT = static_cast<std::size_t>(CURSOR_EXTENT);
    std::vector<std::uint32_t> pixels(ROW_COUNT * ROW_COUNT);
    for (std::size_t row = 0; row < ROW_COUNT; ++row) {
        std::copy_n(source->pixels.get() + row * ROW_COUNT, ROW_COUNT, pixels.data() + (ROW_COUNT - 1 - row) * ROW_COUNT);
    }
    scaled.reset();
    return pixels;
}

float SystemCursor::scaled_hot_spot(std::int32_t hot_spot, std::int32_t extent) {
    auto const scale = static_cast<float>(CURSOR_EXTENT) / static_cast<float>(extent);
    return scale * static_cast<float>(hot_spot);
}

void SystemCursor::show(SystemCursor* cursor) {
    mouse_cursor_shape() = cursor == nullptr ? SystemCursorType::arrow : cursor->shape;
    engine::Renderer::instance()->set_cursor(cursor == nullptr ? nullptr : cursor);
}

IntrusivePointer<SystemCursor> SystemCursor::for_type(SystemCursorType type) {
    auto* const state = engine::gui::GuiState::instance();
    if (type > SystemCursorType::crosshair || state == nullptr) {
        return {};
    }
    auto& cached = state->system_cursors[static_cast<std::size_t>(type)];
    if (type != SystemCursorType::arrow && cached == nullptr) {
        cached = engine::Renderer::instance()->create_system_cursor(type);
    }
    return cached;
}

void SystemCursor::push_wait() {
    if (engine::gui::GuiState::instance() == nullptr) {
        return;
    }
    if (wait_cursor_depth == 0) {
        auto const cursor = for_type(SystemCursorType::wait);
        show(cursor.get());
    }
    wait_cursor_depth = wait_cursor_depth + 1;
}

void SystemCursor::pop_wait() {
    auto* const state = engine::gui::GuiState::instance();
    if (state == nullptr || wait_cursor_depth < 1) {
        return;
    }
    wait_cursor_depth = wait_cursor_depth - 1;
    if (wait_cursor_depth != 0) {
        return;
    }
    show(state->locked_cursor.get());
}
}
