#include "engine/scene_light_chunk.hpp"

#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/light.hpp"
#include "engine/scene_model_chunks.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
namespace {
constexpr std::uint32_t LIGHT_TRAILING_COUNT = 12;
}

void SceneLightChunk::write_light_color(File* file, std::uint32_t color) {
    auto const maximum = 255.0f;
    auto const red = static_cast<float>(color & 0xff) / maximum;
    auto const green = static_cast<float>((color >> 8) & 0xff) / maximum;
    auto const blue = static_cast<float>((color >> 16) & 0xff) / maximum;
    ChunkedFile::write_float(file, red);
    ChunkedFile::write_float(file, green);
    ChunkedFile::write_float(file, blue);
    ChunkedFile::write_float(file, 0.0f);
}

void SceneLightChunk::read_light_color(File* file, std::uint32_t& color) {
    auto const red = ChunkedFile::read_float(file);
    auto const green = ChunkedFile::read_float(file);
    auto const blue = ChunkedFile::read_float(file);
    ChunkedFile::read_float(file);
    PackedColor packed{.channels = color};
    packed.set_red_fraction(red);
    packed.set_green_fraction(green);
    packed.set_blue_fraction(blue);
    packed.set_alpha(0xff);
    color = packed.channels;
}

SceneLightChunk::SceneLightChunk(Model* new_model, Node* new_node) {
    model = IntrusivePointer<Model>::retained(new_model);
    node = IntrusivePointer<Node>::retained(new_node);
}

SceneLightChunk::~SceneLightChunk() = default;

std::uint32_t SceneLightChunk::identifier() const {
    return LIGHT_IDENTIFIER;
}

void SceneLightChunk::write(File* file) const {
    auto const* const light = node->light.get();
    ASSERT(light != nullptr);
    ChunkedFile::write_text(file, node->name.c_str());
    ChunkedFile::write_float(file, light->position.x);
    ChunkedFile::write_float(file, light->position.y);
    ChunkedFile::write_float(file, light->position.z);
    ChunkedFile::write_float(file, light->position.w);
    write_light_color(file, light->specular_color);
    write_light_color(file, light->diffuse_color);
    write_light_color(file, light->diffuse_color);
    ChunkedFile::write_bool(file, light->directional);
    ChunkedFile::write_float(file, light->color_scale);
    for (std::uint32_t position = 0; position != LIGHT_TRAILING_COUNT; ++position) {
        ChunkedFile::write_uint32(file, 0);
    }
}

void SceneLightChunk::read(File* file) {
    auto* const light = node->light.get();
    ASSERT(light != nullptr);
    ChunkedFile::read_string(file, &node->name);
    light->position.x = ChunkedFile::read_float(file);
    light->position.y = ChunkedFile::read_float(file);
    light->position.z = ChunkedFile::read_float(file);
    light->position.w = ChunkedFile::read_float(file);
    read_light_color(file, light->specular_color);
    read_light_color(file, light->diffuse_color);
    for (std::size_t position = 0; position != 4; ++position) {
        ChunkedFile::read_float(file);
    }
    light->directional = ChunkedFile::read_bool(file);
    light->color_scale = ChunkedFile::read_float(file);
    for (std::uint32_t position = 0; position != LIGHT_TRAILING_COUNT; ++position) {
        ChunkedFile::read_uint32(file);
    }
}
}
