#pragma once

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/bitmap.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/package_builder_path_pair.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::zipfile {
struct ZipFile;
}

namespace engine::nlvm {
struct ClassFileCache;
}

namespace nolimits {
struct NLCoaster;
struct Park;
struct Script;
struct ScriptCollection;
struct UsedPack;

struct PackageBuilder {
    Park* park = nullptr;
    engine::FilePath current_path;
    engine::FilePath park_file;
    std::vector<engine::FilePath> absolute_files;
    std::vector<engine::FilePath> additional_files;
    std::vector<engine::FilePath> protocol_files;
    std::vector<engine::FilePath> outside_files;
    std::vector<PackageBuilderPathPair> path_pairs;
    engine::IntrusivePointer<engine::nlvm::ClassFileCache> class_file_cache;
    engine::IntrusivePointer<engine::Bitmap> preview_image;
    engine::FilePath preview_path;
    engine::FilePath absolute_files_directory;
    std::int32_t absolute_files_depth = 0;
    bool has_errors = false;

    PackageBuilder() = default;
    PackageBuilder(PackageBuilder const&) = delete;
    PackageBuilder& operator=(PackageBuilder const&) = delete;
    ~PackageBuilder();

    void add_file(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, bool allow_absolute);
    void add_file_with_references(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, bool allow_absolute);
    void add_file_relative_to(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, engine::FilePath const* directory,
                              bool allow_absolute);
    void add_background_plant_files(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, bool allow_absolute);
    void load_preview_image(engine::JobState* job, engine::FilePath const* path);
    void add_environment_file(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, bool allow_absolute);
    void add_script_collection_files(engine::JobState* job, engine::FilePath const* base, ScriptCollection const* scripts, bool allow_absolute);
    void add_script_dependencies(engine::JobState* job, engine::FilePath const* base, Script const* script, bool allow_absolute);
    void add_shader_program_files(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, bool extended_options,
                                  std::vector<engine::FilePath>* visited, bool allow_absolute);
    void add_material_texture_files(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, bool allow_absolute);
    void add_coaster_files(engine::JobState* job, engine::FilePath const* base, NLCoaster const* coaster, bool allow_absolute);
    void add_scene_object_file(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, bool allow_absolute);
    void add_model_file(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, engine::FilePath const* directory,
                        bool allow_absolute);
    void add_autodesk_model_files(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, bool allow_absolute);
    void add_lightwave_object_files(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, engine::FilePath const* directory,
                                    bool allow_absolute);
    void add_lightwave_scene_files(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, engine::FilePath const* directory,
                                   bool allow_absolute);
    void add_collada_files(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, engine::FilePath const* directory,
                           bool allow_absolute);
    void add_wavefront_files(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, bool allow_absolute);
    void prepare_absolute_files_directory();
    engine::FilePath const* original_path(engine::FilePath const* path);
    engine::FilePath map_path(engine::FilePath const& path, engine::FilePath const& base);
    void add_gltf_files(engine::JobState* job, engine::FilePath const* base, engine::FilePath const* path, engine::FilePath const* directory,
                        bool allow_absolute);
    void collect_files(engine::JobState* job, Park* park, engine::FilePath const* current_path, engine::FilePath const* park_file);
    bool write_park_file(engine::JobState* job, engine::File* file);
    void collect_used_packs(std::vector<UsedPack>* packs);
    bool write_index(engine::JobState* job, engine::zipfile::ZipFile* zip, engine::FilePath const* files_prefix);
    bool write(engine::JobState* job, engine::FilePath const* package_path);

private:
    static bool starts_with_slash(engine::FilePath const* path);
    static bool contains_path_case_insensitive(std::vector<engine::FilePath> const& paths, engine::FilePath const& path);
    static void report_system_error(engine::JobState* job, std::string const& text);
    static std::string cannot_add_file_to_package_text(engine::FilePath const& path);
};

}
