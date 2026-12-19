#include "engine/gltf_asset.hpp"

#include "engine/allege.hpp"
#include "engine/binary_file.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/collada/collada_conversion.hpp"
#include "engine/color.hpp"
#include "engine/gltf_conversion.hpp"
#include "engine/gltf_export.hpp"
#include "engine/gltf_loader.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/job_used_in_scope.hpp"
#include "engine/log_function.hpp"
#include "engine/renderer.hpp"
#include "engine/scene_model.hpp"
#include "engine/scene_model_loading.hpp"
#include "engine/string_tools.hpp"
#include "engine/texture_load_options.hpp"
#include "third_party/tinygltf/tinygltf.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr std::int32_t DEFAULT_MATERIAL_INDEX = -1;

void resolve_bone_nodes(JobState& job, tinygltf::Model const* source, Model* target, ConvertedNodes const& nodes) {
    auto const mesh_count = static_cast<std::int32_t>(target->mesh_count());
    for (std::int32_t mesh_index = 0; mesh_index < mesh_count; ++mesh_index) {
        auto* const mesh = target->mesh_at(mesh_index);
        auto const part_count = mesh->part_count;
        for (std::int64_t part_index = 0; part_index < part_count; ++part_index) {
            auto& part = mesh->parts[part_index];
            auto const bone_index = part.bone_index;
            part.bone_node = nullptr;
            if (bone_index < 0 || source->nodes.size() <= static_cast<std::uint64_t>(bone_index)) {
                job.add_error("Invalid bone node index");
                continue;
            }
            auto const found = nodes.find(static_cast<std::int32_t>(bone_index));
            if (found == nodes.end()) {
                job.add_error("Invalid bone node index");
                continue;
            }
            part.bone_node = found->second.reference.get();
        }
    }
}
}

IntrusivePointer<Model> GltfAsset::convert(JobState& job, FilePath const& directory, SceneLoadOptions* options) {
    GltfTextureCache texture_cache;
    auto* const target = collada::create_conversion_model(directory);
    IntrusivePointer<Model> result(target);
    auto const* const source = model.get();
    auto const default_scene = source->defaultScene;
    if (default_scene < 0 || source->scenes.size() <= static_cast<std::size_t>(default_scene)) {
        return result;
    }
    ConvertedMaterials materials;
    std::int32_t material_index = 0;
    for (auto const& material : source->materials) {
        auto converted = convert_material(&material, texture_cache, options);
        materials.try_emplace(material_index, std::move(converted));
        ++material_index;
    }
    ConvertedMaterial default_material = {.material = Material::create()};
    default_material.material->reset();
    materials.try_emplace(DEFAULT_MATERIAL_INDEX, std::move(default_material));
    ConvertedMeshes meshes;
    for (auto const& mesh : source->meshes) {
        meshes.emplace_back();
        auto* const converted = new StandardMesh();
        meshes.back().reset(converted);
        convert_gltf_mesh(source, &mesh, converted, materials, options);
        if (meshes.back() != nullptr) {
            target->add_mesh(meshes.back().get());
        }
    }
    target->update_material_list();
    ASSERT(meshes.size() == source->meshes.size());
    ConvertedNodes nodes;
    for (auto const node_index : source->scenes[default_scene].nodes) {
        convert_gltf_node(source, nullptr, node_index, target, meshes, nodes, options->skinned_model);
    }
    for (auto const& animation : source->animations) {
        for (auto const& channel : animation.channels) {
            convert_gltf_animation_channel(&channel, &animation, source, nodes);
        }
    }
    if (options->skinned_model) {
        resolve_bone_nodes(job, source, target, nodes);
        target->mark_skinned_mesh_nodes();
    }
    target->rebuild_mesh_list();
    target->update_material_list();
    target->build_key_caches();
    return result;
}

std::int32_t GltfAsset::add_texture(FilePath const& path) {
    auto& source_files = this->source_files;
    for (auto const& source : source_files) {
        if (source.path.text == path.text) {
            return source.texture_index;
        }
    }
    auto& created = source_files.emplace_back();
    created.path.assign(path);
    auto& model = *this->model;
    ASSERT(model.textures.size() < std::size_t(INT32_MAX));

    created.texture_index = static_cast<std::int32_t>(model.textures.size());
    model.textures.emplace_back();
    model.textures.back().sampler = 0;
    model.samplers.emplace_back();
    ASSERT(model.images.size() < std::size_t(INT32_MAX));

    model.textures.back().source = static_cast<std::int32_t>(model.images.size());
    model.images.emplace_back();
    FilePath file_name;
    file_name.text = path.file_name();
    FilePath stem = file_name;
    stem.remove_extension();
    model.images.back().name = stem.text;
    model.images.back().uri = file_name.text;
    return created.texture_index;
}

void GltfAsset::save(JobState& job, FilePath const& path, bool binary) {
    tinygltf::TinyGLTF gltf;
    GltfLoadContext context{.job = &job, .asset = this, .directory = {}, .reads_image_contents = false};
    path.get_directory(context.directory);
    gltf.SetFsCallbacks({&gltf_file_exists, &gltf_expand_file_path, &gltf_read_whole_file, &gltf_write_whole_file, &context});
    gltf.SetImageLoader(&gltf_load_image_data, &context);
    std::string text;
    path.get_text(text);
    log_verbose("GLTFSceneInternal::saveToFile: %s\n", path.text.c_str());
    if (!gltf.WriteGltfSceneToFile(model.get(), text, false, false, true, binary)) {
        job.add_error(binary ? "Cannot write glb file" : "Cannot write gltf file");
    }
}

namespace {
constexpr std::uint32_t CHECK_SECTIONS_ALL = 0x7f;
}

std::unique_ptr<GltfAsset> GltfAsset::load(JobState* job, FilePath const* path) {
    std::unique_ptr<GltfAsset> result;
    if (path->text.empty()) {
        return result;
    }
    std::vector<std::uint8_t> bytes;
    if (!load_binary_file(*job, *path, bytes) || bytes.empty()) {
        return result;
    }
    std::string extension;
    path->get_extension(extension);
    to_lower(extension);
    auto const is_binary = extension == ".glb";
    auto* const asset = new GltfAsset();
    auto* const source_model = new tinygltf::Model();
    asset->model.reset(source_model);
    result.reset(asset);
    tinygltf::TinyGLTF gltf;
    GltfLoadContext context{.job = job, .asset = asset, .directory = {}, .reads_image_contents = false};
    path->get_directory(context.directory);
    gltf.SetFsCallbacks({&gltf_file_exists, &gltf_expand_file_path, &gltf_read_whole_file, &gltf_write_whole_file, &context});
    gltf.SetImageLoader(&gltf_load_image_data, &context);
    JobUsedInScope const used_in_scope(*job, *path);
    std::string warning;
    std::string error;
    std::string const base_directory;
    auto const size = bytes.size();
    ASSERT(size < std::size_t(UINT32_MAX));
    auto const loaded = is_binary ? gltf.LoadBinaryFromMemory(source_model, &error, &warning, bytes.data(), static_cast<unsigned int>(size), base_directory,
                                                              CHECK_SECTIONS_ALL)
                                  : gltf.LoadASCIIFromString(source_model, &error, &warning, reinterpret_cast<char const*>(bytes.data()),
                                                             static_cast<unsigned int>(size), base_directory, CHECK_SECTIONS_ALL);
    std::vector<std::uint8_t>().swap(bytes);
    if (!warning.empty()) {
        add_job_warning_formatted(*job, "%s", warning.c_str());
    }
    if (!error.empty()) {
        job->add_error(error.c_str());
    }
    if (!loaded) {
        job->add_file_failure(*path, false);
        return result;
    }
    auto const& version = source_model->asset.version;
    if (version == "1.0") {
        result.reset();
        job->add_error("glTF 1.0 files are not supported");
        return result;
    }
    if (version.empty()) {
        result.reset();
        job->add_error("asset version not specified");
        return result;
    }
    if (version.compare("2.0") != 0) {
        result.reset();
        job->add_error("Unknown glTF version. Only glTF 2.0 files are supported");
        return result;
    }
    log_verbose("Loaded glTF: %s\n", path->text.c_str());
    return result;
}

namespace {
constexpr std::uint32_t mask_blend_flag = 0x1;

constexpr std::uint32_t alpha_blend_flag = 0x2;

constexpr std::uint32_t double_sided_flag = 0x80;

constexpr std::uint32_t surface_flags_mask = 0x30000;

constexpr std::uint32_t metallic_roughness_surface_flag = 0x10000;

constexpr std::uint32_t specular_glossiness_surface_flag = 0x20000;

constexpr TextureFlag main_texture_flags = TextureFlag::srgb | TextureFlag::mipmaps;

constexpr TextureFlag plain_texture_flags = TextureFlag::mipmaps;

constexpr TextureFlag bump_texture_flags = TextureFlag::no_compress | TextureFlag::mipmaps;

constexpr std::size_t BASE_COLOR_COMPONENT_COUNT = 4;

constexpr std::size_t SPECULAR_COMPONENT_COUNT = 3;

using MapSetter = void (MaterialTextures::*)(FilePath const&);

using ExtraDataSetter = void (MaterialTextures::*)(std::int32_t);

struct MaterialConversion {
    GltfAsset const* asset;
    GltfTextureCache& texture_cache;
    Material* material;
    std::unique_ptr<MaterialTextures> textures;

    static std::optional<std::int32_t> extension_texture_index(tinygltf::Value const& extension, char const* key) {
        if (!extension.Has(key)) {
            return std::nullopt;
        }
        auto const& texture = extension.Get(key);
        if (!texture.Has("index")) {
            return std::nullopt;
        }
        auto const& index = texture.Get("index");
        if (!index.IsInt()) {
            return std::nullopt;
        }
        return index.Get<int>();
    }

    MaterialTextures& textures_for_write() {
        if (textures == nullptr) {
            textures = make_material_textures();
        }
        return *textures;
    }

    void assign_texture(std::int32_t texture_index, PixelFormat format, TextureFlag flags, MapSetter set_map, ExtraDataSetter set_extra_data) {
        FilePath name;
        std::shared_ptr<Texture> texture;
        asset->resolve_texture(texture_cache, texture_index, format, &flags, &name, &texture);
        if (!name.text.empty()) {
            (textures_for_write().*set_map)(name);
            return;
        }
        if (texture == nullptr) {
            return;
        }
        auto& target = textures_for_write();
        auto const index = material->add_extra_texture(std::move(texture));
        (target.*set_extra_data)(static_cast<std::int32_t>(index));
    }

    void apply_alpha(tinygltf::Material const& source, SceneLoadOptions const* options) {
        if (source.alphaMode == "BLEND") {
            material->flags |= alpha_blend_flag;
        } else if (source.alphaMode == "MASK" && source.alphaCutoff == 0.5) {
            material->flags |= mask_blend_flag;
        }
        material->flags &= ~double_sided_flag;
        if (source.doubleSided && options->lightwave_option) {
            material->flags |= double_sided_flag;
        }
    }

    void apply_metallic_roughness(tinygltf::Material const& source) {
        auto const& pbr = source.pbrMetallicRoughness;
        asset->apply_main_texture(material, texture_cache, pbr.baseColorTexture.index);
        Vector4<float> base_color = {.x = 1.0f, .y = 1.0f, .z = 1.0f, .w = 1.0f};
        if (pbr.baseColorFactor.size() == BASE_COLOR_COMPONENT_COUNT) {
            base_color = {.x = static_cast<float>(pbr.baseColorFactor[0]),
                          .y = static_cast<float>(pbr.baseColorFactor[1]),
                          .z = static_cast<float>(pbr.baseColorFactor[2]),
                          .w = static_cast<float>(pbr.baseColorFactor[3])};
        }
        PackedColor color;
        color.set_from_linear_rgba(base_color);
        material->color = color.channels;
        material->flags = (material->flags & ~surface_flags_mask) | metallic_roughness_surface_flag;
        material->surface_parameters = {
            .x = static_cast<float>(pbr.metallicFactor), .y = static_cast<float>(pbr.roughnessFactor), .z = 0.0f, .w = 0.0f};
        assign_texture(pbr.metallicRoughnessTexture.index, PixelFormat::rgba8, plain_texture_flags, &MaterialTextures::set_metallic_roughness_map,
                       &MaterialTextures::set_metallic_roughness_map_extra_data);
    }

    void apply_specular_glossiness(tinygltf::Value const& extension) {
        material->color = 0xffffffff;
        if (auto const diffuse_index = extension_texture_index(extension, "diffuseTexture")) {
            asset->apply_main_texture(material, texture_cache, *diffuse_index);
        }
        if (auto const glossiness_index = extension_texture_index(extension, "specularGlossinessTexture")) {
            assign_texture(*glossiness_index, PixelFormat::rgba8, main_texture_flags, &MaterialTextures::set_metallic_roughness_map,
                           &MaterialTextures::set_metallic_roughness_map_extra_data);
        }
        auto const specular = [&extension]() -> Vector3<float> {
            Vector3<float> factor = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
            if (!extension.Has("specularFactor")) {
                return factor;
            }
            auto const& value = extension.Get("specularFactor");
            if (!value.IsArray() || value.ArrayLen() != SPECULAR_COMPONENT_COUNT) {
                return factor;
            }
            auto const& x = value.Get(0);
            auto const& y = value.Get(1);
            auto const& z = value.Get(2);
            if (!x.IsNumber() || !y.IsNumber() || !z.IsNumber()) {
                return factor;
            }
            return {.x = static_cast<float>(x.GetNumberAsDouble()),
                    .y = static_cast<float>(y.GetNumberAsDouble()),
                    .z = static_cast<float>(z.GetNumberAsDouble())};
        }();
        material->flags = (material->flags & ~surface_flags_mask) | specular_glossiness_surface_flag;
        material->surface_parameters = {.x = specular.x, .y = specular.y, .z = specular.z, .w = 1.0f};
    }

    void apply_occlusion_emission_and_normal(tinygltf::Material const& source) {
        assign_texture(source.occlusionTexture.index, PixelFormat::rgba8, plain_texture_flags, &MaterialTextures::set_ambient_occlusion_map,
                       &MaterialTextures::set_ambient_occlusion_map_extra_data);
        assign_texture(source.emissiveTexture.index, PixelFormat::rgba8, main_texture_flags, &MaterialTextures::set_emission_map,
                       &MaterialTextures::set_emission_map_extra_data);
        if (Renderer::instance()->get_boolean(RendererBoolean::red_green_textures)) {
            textures_for_write().bump_map_options |= BumpMapOption::red_green_normal_map;
            assign_texture(source.normalTexture.index, PixelFormat::rg8, plain_texture_flags, &MaterialTextures::set_plain_bump_map,
                           &MaterialTextures::set_plain_bump_map_extra_data);
            return;
        }
        assign_texture(source.normalTexture.index, PixelFormat::rgba8, bump_texture_flags, &MaterialTextures::set_plain_bump_map,
                       &MaterialTextures::set_plain_bump_map_extra_data);
    }
};
}

std::shared_ptr<Texture> GltfAsset::fetch_texture(GltfTextureCache& texture_cache, std::int32_t image_index, PixelFormat format,
                                                 TextureFlag const* flags) const {
    std::shared_ptr<Texture> texture;
    if (image_index < 0) {
        return texture;
    }
    if (loaded_objects.size() <= static_cast<std::uint32_t>(image_index)) {
        return texture;
    }
    auto* const image = loaded_objects[image_index].get();
    if (image == nullptr) {
        return texture;
    }
    for (auto const& entry : texture_cache) {
        if (entry.image_index != image_index || entry.format != format || entry.flags != *flags) {
            continue;
        }
        texture = entry.texture;
        break;
    }
    if (texture != nullptr) {
        return texture;
    }
    auto const requested_flags = *flags;
    texture = create_texture_from_bitmap(static_cast<Bitmap*>(image), format, &requested_flags);
    if (texture == nullptr) {
        return texture;
    }
    auto& entry = texture_cache.emplace_back();
    entry.texture = texture;
    entry.image_index = image_index;
    entry.format = format;
    entry.flags = *flags;
    return texture;
}

void GltfAsset::resolve_texture(GltfTextureCache& texture_cache, std::int32_t texture_index, PixelFormat format, TextureFlag const* flags, FilePath* name,
                                std::shared_ptr<Texture>* texture) const {
    name->clear();
    texture->reset();
    if (texture_index < 0) {
        return;
    }
    auto const* const model = this->model.get();
    if (model->textures.size() <= static_cast<std::uint32_t>(texture_index)) {
        return;
    }
    auto const source = model->textures[texture_index].source;
    if (source < 0) {
        return;
    }
    if (model->images.size() <= static_cast<std::uint32_t>(source)) {
        return;
    }
    auto const& uri = model->images[source].uri;
    if (!uri.empty()) {
        name->assign_string(uri);
        return;
    }
    auto const& loaded_objects = this->loaded_objects;
    if (loaded_objects.size() <= static_cast<std::uint32_t>(source)) {
        return;
    }
    if (loaded_objects[source].get() == nullptr) {
        return;
    }
    auto const requested_flags = *flags;
    *texture = fetch_texture(texture_cache, source, format, &requested_flags);
}

void GltfAsset::apply_main_texture(Material* material, GltfTextureCache& texture_cache, std::int32_t texture_index) const {
    FilePath name;
    std::shared_ptr<Texture> texture;
    constexpr auto flags = main_texture_flags;
    resolve_texture(texture_cache, texture_index, PixelFormat::rgba8, &flags, &name, &texture);
    if (!name.text.empty()) {
        material->set_texture(name);
        return;
    }
    if (texture == nullptr) {
        return;
    }
    auto const index = material->add_extra_texture(std::move(texture));
    material->set_main_texture_index(static_cast<std::int32_t>(index));
}

ConvertedMaterial GltfAsset::convert_material(tinygltf::Material const* source, GltfTextureCache& texture_cache, SceneLoadOptions const* options) {
    ConvertedMaterial result = {.material = Material::create(), .double_sided = source->doubleSided};
    auto* const material = result.material.get();
    material->reset();
    material->set_name(source->name);
    MaterialConversion conversion = {.asset = this, .texture_cache = texture_cache, .material = material};
    conversion.apply_alpha(*source, options);
    if (auto const specular_glossiness = source->extensions.find("KHR_materials_pbrSpecularGlossiness"); specular_glossiness != source->extensions.end()) {
        conversion.apply_specular_glossiness(specular_glossiness->second);
    } else {
        conversion.apply_metallic_roughness(*source);
    }
    conversion.apply_occlusion_emission_and_normal(*source);
    if (conversion.textures != nullptr) {
        material->set_textures(conversion.textures);
    }
    return result;
}
}
