#pragma once

#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/file_path.hpp"
#include "engine/scene_model_loading.hpp"
#include "third_party/tinygltf/tinygltf.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct GltfLoadContext {
    JobState* job;
    GltfAsset* asset;
    FilePath directory;
    bool reads_image_contents;

    bool store_decoded_image(BitmapLoaderAndSaverReference const& loader, int image_index, std::string* error, char const* error_format,
                             char const* loaded_format, tinygltf::Image* image, unsigned char const* bytes, int size) const;
};

bool gltf_file_exists(std::string const& path, void* user_data);
std::string gltf_expand_file_path(std::string const& path, void* user_data);
bool gltf_read_whole_file(std::vector<unsigned char>* bytes, std::string* error, std::string const& path, void* user_data);
bool gltf_write_whole_file(std::string* error, std::string const& path, std::vector<unsigned char> const& bytes, void* user_data);
bool gltf_load_image_data(tinygltf::Image* image, int image_index, std::string* error, std::string* warning, int required_width,
                          int required_height, unsigned char const* bytes, int size, void* user_data);
}
