#include "engine/gui/gui_skin.hpp"

#include "engine/bitmap.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/skin_font.hpp"
#include "engine/job_state.hpp"
#include "engine/renderer.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace engine::gui {
Skin::Skin() : data(std::make_unique<SkinData>()) {
}

Skin::~Skin() = default;

bool Skin::load(JobState& job, GuiParameters const& parameters, std::string const& variant) {
    data = std::make_unique<SkinData>();
    return data->load(job, parameters, this, variant);
}

void Skin::reset() {
    data = std::make_unique<SkinData>();
}

SkinData* Skin::skin_data() const {
    return data.get();
}

SkinClass* Skin::find_class(char const* class_name) const {
    for (auto const& skin_class : data->classes) {
        if (skin_class->name == class_name) {
            return skin_class.get();
        }
    }
    return nullptr;
}

RefObject* Skin::find_bitmap(char const* bitmap_name) const {
    for (auto const& named_bitmap : data->named_bitmaps) {
        if (named_bitmap.name == bitmap_name) {
            return named_bitmap.bitmap.get();
        }
    }
    return nullptr;
}

bool Skin::find_color(char const* color_name, std::uint32_t* color) const {
    return data->find_color(color_name, color);
}

IntrusivePointer<Bitmap> Skin::bitmap(char const* bitmap_name) const {
    return IntrusivePointer<Bitmap>::retained(static_cast<Bitmap*>(find_bitmap(bitmap_name)));
}

bool Skin::find_font(char const* font_name, FilePath* file, std::int32_t* pixel_size, bool* antialiasing,
                     bool* no_lcd_smooth) const {
    for (auto const& font : data->fonts) {
        if (font.name == font_name) {
            file->assign(font.file);
            *pixel_size = font.pixel_size;
            *antialiasing = font.antialiasing;
            *no_lcd_smooth = font.no_lcd_smooth;
            return true;
        }
    }
    return false;
}
}
