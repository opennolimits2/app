#include "engine/back_buffer_size.hpp"

#include "engine/gui/gui_types.hpp"
#include "engine/scalar_math.hpp"

#include <algorithm>

namespace engine {

void BackBufferSize::fit_viewport(gui::Rect* viewport, gui::Size const* content, bool stretch) const {
    auto const* const target = this;
    viewport->x = 0;
    viewport->y = 0;
    viewport->width = target->width;
    viewport->height = target->height;
    auto const width_difference = target->width - content->width;
    if (width_difference == 0 && target->height == content->height) {
        return;
    }
    if (stretch) {
        if (content->width < 1 || content->height < 1 || target->width < 1 || target->height < 1) {
            return;
        }
        auto const content_aspect = static_cast<float>(content->width) / static_cast<float>(content->height);
        auto const target_width = static_cast<float>(target->width);
        auto const target_height = static_cast<float>(target->height);
        auto const target_aspect = target_width / target_height;
        if (target_aspect > content_aspect) {
            auto const height = std::max(target->height, engine::round_to_integer(target_width / content_aspect));
            viewport->height = height;
            viewport->y = -((height - target->height) >> 1);
            return;
        }
        if (!(target_aspect < content_aspect)) {
            return;
        }
        auto const width = std::max(target->width, engine::round_to_integer(content_aspect * target_height));
        viewport->width = width;
        viewport->x = -((width - target->width) >> 1);
        return;
    }
    if (width_difference == 0 && target->height > content->height) {
        viewport->y = (target->height - content->height) >> 1;
        viewport->height = content->height;
        return;
    }
    if (content->height == target->height && target->width > content->width) {
        viewport->x = width_difference >> 1;
        viewport->width = content->width;
        return;
    }
    if (content->width < 1 || content->height < 1 || target->width < 1 || target->height < 1) {
        return;
    }
    auto const content_aspect = static_cast<float>(content->width) / static_cast<float>(content->height);
    auto const target_width = static_cast<float>(target->width);
    auto const target_height = static_cast<float>(target->height);
    auto const target_aspect = target_width / target_height;
    if (target_aspect > content_aspect) {
        auto const width = std::min(target->width, std::max(engine::round_to_integer(content_aspect * target_height), 1));
        viewport->width = width;
        viewport->x = (target->width - width) >> 1;
        return;
    }
    if (!(target_aspect < content_aspect)) {
        return;
    }
    auto const height = std::min(target->height, std::max(engine::round_to_integer(target_width / content_aspect), 1));
    viewport->height = height;
    viewport->y = (target->height - height) >> 1;
}

bool BackBufferSize::fit_scaled_viewport(gui::Rect* viewport, gui::Size const* content) const {
    if (content->width > width || content->height > height) {
        return false;
    }
    auto const cross = static_cast<std::int64_t>(content->width) * height - static_cast<std::int64_t>(content->height) * width;
    auto const tolerance = static_cast<std::int64_t>(width + height) / 2 + 1;
    if (cross > tolerance || -cross > tolerance) {
        return false;
    }
    viewport->x = 0;
    viewport->y = 0;
    viewport->width = width;
    viewport->height = height;
    return true;
}

}
