#include "nolimits/menu_background.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/svg_image.hpp"
#include "engine/job_state.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace nolimits {
MenuBackground::MenuBackground(engine::gui::WindowStyle const* style, bool cropped) : Window(style), cropped(cropped) {
    apply_current_skin();
    std::uint32_t const flags = engine::gui::image_flag_bit(engine::gui::ImageFlag::keep_proportions) |
                                engine::gui::image_flag_bit(engine::gui::ImageFlag::mouse_events_disabled);
    logo = engine::gui::create_image_view(flags);
    engine::JobState job;
    logo->load_path_image(job, engine::FilePath("base:data/graphics/logo.svg"));
    engine::IntrusivePointer<engine::gui::View> const added{engine::IntrusivePointer<engine::gui::View>::retained(logo.get())};
    content_view_object()->add_child_view(&added);
}

void MenuBackground::apply_skin(engine::gui::Skin* applied) {
    engine::gui::GUIObject::apply_skin(applied);
    applied->find_color("menuBackground", &background_color);
}

void MenuBackground::place(engine::gui::Size screen) {
    auto const width = static_cast<float>(screen.width);
    auto const height = static_cast<float>(screen.height);
    auto const unit = cropped ? std::max(width / 16.0f, height / 9.0f) : std::min(width / 16.0f, height / 9.0f);
    auto const backdrop_width = unit * 16.0f;
    auto const backdrop_height = unit * 9.0f;
    auto const backdrop_x = (width - backdrop_width) * 0.5f;
    auto const backdrop_y = (height - backdrop_height) * 0.5f;
    if (cropped) {
        set_frame(0, 0, screen.width, screen.height);
    } else {
        set_frame(static_cast<std::int32_t>(backdrop_x), static_cast<std::int32_t>(backdrop_y), static_cast<std::int32_t>(backdrop_width),
                  static_cast<std::int32_t>(backdrop_height));
    }
    auto area = logo_rect(backdrop_x, backdrop_y, backdrop_width, backdrop_height);
    area.x -= rect.x;
    area.y -= rect.y;
    engine::gui::set_rect(*logo, area);
}

engine::gui::Rect MenuBackground::logo_rect(float backdrop_x, float backdrop_y, float backdrop_width, float backdrop_height) {
    return {.x = static_cast<std::int32_t>(backdrop_x + backdrop_width * 0.15f),
            .y = static_cast<std::int32_t>(backdrop_y),
            .width = static_cast<std::int32_t>(backdrop_width * 0.7f),
            .height = static_cast<std::int32_t>(backdrop_height * 0.8f)};
}

engine::IntrusivePointer<engine::Bitmap> MenuBackground::render(engine::BitmapSize size) {
    engine::PackedColor background{.channels = 0xffffffff};
    if (auto* current = engine::gui::skin(); current != nullptr) {
        current->find_color("menuBackground", &background.channels);
    }
    auto result = engine::create_bitmap();
    result->set_size(size);
    result->fill(background.channels);
    engine::JobState job;
    auto const svg = engine::SvgImage::load(job, engine::FilePath("base:data/graphics/logo.svg"));
    if (svg == nullptr) {
        return result;
    }
    auto const area = logo_rect(0.0f, 0.0f, static_cast<float>(size.width), static_cast<float>(size.height));
    auto const logo_pixels = svg->rasterize({.width = area.width, .height = area.height});
    for (std::int32_t row = 0; row < area.height; ++row) {
        auto const target_row = size.height - 1 - (area.y + row);
        auto const source_row = area.height - 1 - row;
        for (std::int32_t column = 0; column < area.width; ++column) {
            engine::PackedColor const source{.channels = logo_pixels->pixels[static_cast<std::size_t>(source_row * area.width + column)]};
            auto& target = result->pixels[static_cast<std::size_t>(target_row * size.width + area.x + column)];
            engine::PackedColor blended{.channels = target};
            auto const alpha = source.alpha();
            for (std::size_t channel = 0; channel < 3; ++channel) {
                blended.set_channel(channel, static_cast<std::uint8_t>((source.channel(channel) * alpha + blended.channel(channel) * (255 - alpha) + 127) / 255));
            }
            target = blended.channels;
        }
    }
    return result;
}
}
