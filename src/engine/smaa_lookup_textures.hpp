#pragma once

#include "engine/gui/gui_timer_callback.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/pixel_format.hpp"
#include "engine/texture_flag.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace engine {
struct Texture;

struct SMAALookupTextures : RefObject {
    ~SMAALookupTextures() override;

    std::shared_ptr<Texture> area_texture;
    std::shared_ptr<Texture> search_texture;
    std::string shader_source;

    bool create(JobState& job);
    static IntrusivePointer<SMAALookupTextures>& singleton();

private:
    static bool create_lookup_texture(std::shared_ptr<Texture>& texture, std::uint8_t const* data, std::uint64_t data_size, PixelFormat format,
                                      std::int32_t width, std::int32_t height, std::int32_t pitch, TextureFlag flags);
    static std::uint8_t const* area_texture_data();
    static std::uint8_t const* search_texture_data();
};
}
