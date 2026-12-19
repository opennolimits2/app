#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/material.hpp"
#include "engine/pseudo_number_generator_mt19937.hpp"
#include "engine/render_targets.hpp"
#include "engine/texture_image.hpp"
#include "engine/texture_image_levels.hpp"
#include "engine/vector.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <stdexcept>
#include <utility>
#include <vector>

namespace engine {

namespace {


std::int32_t random_slot(float fraction, float count) {
    auto const scaled = fraction * count;
    auto const rounding = !(scaled >= 0.0f) ? -0.49999988f : 0.5f;
    return static_cast<std::int32_t>(scaled + rounding);
}

std::int32_t clamped_slot(std::int32_t slot, std::int32_t last) {
    auto const upper = slot < last ? slot : last;
    return slot > 0 ? upper : 0;
}

std::int32_t first_free_slot(std::vector<bool> const& used, std::int32_t count) {
    for (std::int32_t slot = 0; slot < count; ++slot) {
        if (!used[static_cast<std::size_t>(slot)]) {
            return slot;
        }
    }
    ASSERT(false);
}

std::int32_t take_random_slot(PseudoNumberGeneratorMT19937& generator, std::vector<bool>& used, std::int32_t count) {
    auto const doubled = static_cast<std::int32_t>(static_cast<std::uint32_t>(count) << 1);
    auto attempts = doubled > 1 ? doubled : 1;
    auto const count_as_float = static_cast<float>(count);
    do {
        auto const slot = clamped_slot(random_slot(generator.next_fraction(), count_as_float), count - 1);
        if (!used[static_cast<std::size_t>(slot)]) {
            used[static_cast<std::size_t>(slot)] = true;
            ASSERT(slot >= 0 && slot < count);

            return slot;
        }
        --attempts;
    } while (attempts != 0);
    auto const slot = first_free_slot(used, count);
    used[static_cast<std::size_t>(slot)] = true;
    ASSERT(slot >= 0 && slot < count);

    return slot;
}

std::uint8_t color_byte(float component) {
    auto const shifted = static_cast<double>(component) * 0.5 + 0.5;
    auto const scaled = shifted * 255.0;
    auto const rounding = !(scaled >= 0.0) ? -0x1.ffffffffffffcp-2 : 0.5;
    auto const value = static_cast<std::int32_t>(scaled + rounding);
    auto const upper = value < 255 ? value : 255;
    return static_cast<std::uint8_t>(value > 0 ? upper : 0);
}

}

std::shared_ptr<Texture> create_rotation_disc_texture(std::int32_t width, std::int32_t height, float minimum_angle, float maximum_angle) {
    auto const count = static_cast<std::int32_t>(static_cast<std::uint32_t>(width) * static_cast<std::uint32_t>(height));
    auto const byte_count = static_cast<std::int64_t>(count) * 4;
    std::vector<PackedColor> colors(static_cast<std::size_t>(std::int64_t{count}));
    std::vector<std::int32_t> order(static_cast<std::size_t>(std::int64_t{count}));
    PseudoNumberGeneratorMT19937 generator(0x1571);
    if (count != 0) {
        std::vector<bool> used(static_cast<std::size_t>(count));
        for (std::int32_t index = 0; index < count; ++index) {
            order[static_cast<std::size_t>(index)] = take_random_slot(generator, used, count);
        }
        auto const step = (maximum_angle - minimum_angle) / static_cast<float>(count);
        for (std::int32_t index = 0; index < count; ++index) {
            auto const angle = static_cast<float>(index) * step + minimum_angle;
            auto const sine = std::sin(angle);
            auto const cosine = std::cos(angle);
            auto const direction = normalized(Vector3<float>{.x = sine, .y = cosine, .z = 0.0f});
            auto& color = colors[static_cast<std::size_t>(order[static_cast<std::size_t>(index)])];
            color.set_red(color_byte(direction.x));
            color.set_green(color_byte(direction.y));
            color.set_blue(color_byte(direction.z));
            color.set_alpha(0xff);
        }
    }
    TextureImageLevels levels;
    auto image = std::make_unique<TextureImage>();
    image->reference_data(static_cast<std::uint64_t>(byte_count), reinterpret_cast<std::uint8_t const*>(colors.data()));
    image->format = PixelFormat::rgba8;
    image->size = {.width = width, .height = height};
    image->pitch = width * 4;
    levels.add(std::move(image));
    auto const flags = TextureFlag::no_compress | TextureFlag::no_resize | TextureFlag::point_filter;
    auto texture = levels.create_texture(&flags, 0);
    return texture;
}

}
