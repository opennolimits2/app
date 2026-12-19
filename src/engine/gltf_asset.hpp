#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/pixel_format.hpp"
#include "engine/texture_flag.hpp"
#include "third_party/tinygltf/tinygltf.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <memory>
#include <vector>

namespace engine {
struct ConvertedMaterial;
struct GltfTextureCacheEntry;
struct JobState;
struct Material;
struct Model;
struct SceneLoadOptions;
struct Texture;

struct GltfSourceFile {
    FilePath path;
    std::int32_t texture_index;
};

struct GltfAsset {
    std::vector<IntrusivePointer<RefObject>> loaded_objects;
    std::vector<FilePath> paths;
    std::unique_ptr<tinygltf::Model> model;
    std::vector<GltfSourceFile> source_files;

    std::int32_t add_texture(FilePath const& path);
    void resolve_texture(std::vector<GltfTextureCacheEntry>& texture_cache, std::int32_t texture_index, PixelFormat format, TextureFlag const* flags, FilePath* name,
                         std::shared_ptr<Texture>* texture) const;
    void apply_main_texture(Material* material, std::vector<GltfTextureCacheEntry>& texture_cache, std::int32_t texture_index) const;
    ConvertedMaterial convert_material(tinygltf::Material const* material, std::vector<GltfTextureCacheEntry>& texture_cache, SceneLoadOptions const* options);
    std::shared_ptr<Texture> fetch_texture(std::vector<GltfTextureCacheEntry>& texture_cache, std::int32_t image_index, PixelFormat format,
                                           TextureFlag const* flags) const;
    IntrusivePointer<Model> convert(JobState& job, FilePath const& directory, SceneLoadOptions* options);
    void save(JobState& job, FilePath const& path, bool binary);

    static std::unique_ptr<GltfAsset> load(JobState* job, FilePath const* path);
};
}
