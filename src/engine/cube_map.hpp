#pragma once

#include "engine/pixel_format.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

struct FilePath;
struct JobState;

struct CubeMap {
    std::uint8_t* pixels = nullptr;
    std::vector<float> float_pixels;
    std::uint64_t allocated_size = 0;
    std::uint64_t face_size = 0;
    std::uint64_t float_size = 0;
    std::int32_t size = 0;
    std::uint8_t num_mipmaps = 0;
    PixelFormat pix_format = PixelFormat::none;

    CubeMap() = default;
    CubeMap(CubeMap const&) = delete;
    CubeMap& operator=(CubeMap const&) = delete;
    ~CubeMap();
    bool load(JobState* job_state, FilePath const& path);
    void allocate(std::int32_t edge, PixelFormat format);
    std::uint8_t* face(std::int32_t side, std::int32_t mipmap) const;
    void compute_mipmaps() const;
    void convert_to_float_rgb();
    void convert_to_rgba8() const;
    void blur();
    void low_pass_filter_cube_image_parallel_threaded();
    void fix_seams() const;

    static std::int32_t neighbor_pixel_index(std::int32_t size, std::int32_t side, std::int32_t x, std::int32_t y);
    static void blur_rows(std::int32_t side, std::int32_t size, float const* source, float* destination);
    static void blur_columns(std::int32_t side, std::int32_t size, float const* source, float* destination);
};

}
