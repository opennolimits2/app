#pragma once

#include "engine/gui/base_id_object_searcher.hpp"
#include "engine/gui/default_view_finder.hpp"
#include "engine/gui/find_buddy_spin_button_view_iterator.hpp"
#include "engine/gui/find_next_focus_view_iterator.hpp"
#include "engine/gui/gui_object_iterator_callback.hpp"
#include "engine/gui/gui_window_draw.hpp"
#include "engine/gui/repaint_object_searcher.hpp"
#include "engine/gui/shortcut_key_iterator.hpp"
#include "engine/gui/view_iterator_callback.hpp"
#include "engine/gui/view_searcher.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct RendererContext;
struct Texture;
}

namespace engine::gui {
struct CustomTextureSet : RefObject {
    ~CustomTextureSet() override;
    virtual std::int32_t plane_count() const = 0;
    virtual bool plane_info(RendererContext* context, std::int32_t plane, CustomTextureInfo* info) = 0;
    virtual std::shared_ptr<Texture> plane_texture(std::int32_t plane, std::int32_t index) const = 0;
    virtual std::shared_ptr<Texture> overlay_texture(std::int32_t plane) const;
    virtual void finish_plane(std::int32_t plane) = 0;
};
}
