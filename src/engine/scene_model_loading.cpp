#include "engine/scene_model_loading.hpp"

#include "engine/autodesk/autodesk_loader.hpp"
#include "engine/collada/collada_conversion.hpp"
#include "engine/collada/collada_document.hpp"
#include "engine/collada/document.hpp"
#include "engine/collada_loader.hpp"
#include "engine/collada_timer.hpp"
#include "engine/file_not_found_error.hpp"
#include "engine/file_system.hpp"
#include "engine/gltf_asset.hpp"
#include "engine/job_state.hpp"
#include "engine/job_used_in_scope.hpp"
#include "engine/model.hpp"
#include "engine/native_scene_model_reader.hpp"
#include "engine/string_tools.hpp"
#include "engine/wavefront_classes.hpp"

#include <string>

namespace engine {
IntrusivePointer<Model> load_scene_model(JobState& job, FilePath const& file, FilePath const& directory, SceneLoadOptions* options) {
    if (job.is_failed_file(file)) {
        return {};
    }
    std::string extension;
    file.get_extension(extension);
    to_lower(extension);
    auto opened = open_file(file);
    if (opened == nullptr) {
        auto const error = created_error<FileNotFoundError>(file);
        job.add_load_error(error);
        return {};
    }
    auto result = [&]() -> IntrusivePointer<Model> {
        JobUsedInScope const used_in_scope(job, file);
        if (extension == ".3ds") {
            auto const model = autodesk::AutodeskLoader::load_model(&job, *opened, options->autodesk_verbose);
            if (!model) {
                return {};
            }
            if (options->autodesk_assign_smoothing_groups) {
                model->assign_missing_smoothing_groups();
            }
            return model->convert(directory, options);
        }
        if (extension == ".lwo") {
            lightwave::LoadOptions const load_options{};
            auto const object = load_options.load_object(&job, *opened);
            if (!object) {
                return {};
            }
            return object->convert(job, directory, -1, options->first, options->lightwave_option, options->mark_back_sides, 1.0f);
        }
        if (extension == ".nlm") {
            IntrusivePointer<Model> model(new Model());
            NativeSceneModelReader reader(model.get());
            auto error = ChunkedFile::load(&reader, opened.get());
            if (error == nullptr) {
                return model;
            }
            error.reset();
            return {};
        }
        if (extension == ".lws") {
            lightwave::LoadOptions const load_options{};
            auto const scene = load_options.load_scene(&job, *opened);
            if (!scene) {
                return {};
            }
            return scene->convert(job, directory, options->first, options->lightwave_scene_option, options->lightwave_option,
                                  options->mark_back_sides, 1.0f);
        }
        if (string_equals(extension, ".dae")) {
            ColladaLoader loader;
            ColladaLoadOptions collada_options = {.first = true, .second = false, .timed = options->collada_timed};
            auto const document = loader.parse(&job, &collada_options, opened.get());
            if (!document) {
                return {};
            }
            ColladaTimerReference timer;
            if (collada_options.timed) {
                timer = start_collada_timer("Collada createSceneFromDAE");
            }
            auto* const model = collada::create_conversion_model(directory);
            IntrusivePointer<Model> converted(model);
            collada::ConversionState state(model, document.get(), options);
            state.read_asset();
            for (auto const& geometry : state.document->geometry_library.geometries) {
                auto const* const mesh = geometry->mesh.get();
                if (mesh == nullptr) {
                    continue;
                }
                state.convert_geometry(*geometry, mesh);
            }
            state.convert_materials();
            state.convert_scene_nodes();
            state.convert_animation_time_lines();
            state.bind_helper_nodes();
            state.apply_unit_and_up_axis();
            state.update_cameras_and_lights();
            return converted;
        }
        if (string_equals(extension, ".obj")) {
            ObjectFileLoader loader;
            auto const data = parse_object_file(&loader, &job, opened.get());
            if (!data) {
                return {};
            }
            return convert_object_file(job, data.get(), directory, options);
        }
        if (string_equals(extension, ".gltf") || string_equals(extension, ".glb")) {
            auto const asset = GltfAsset::load(&job, &file);
            if (!asset) {
                return {};
            }
            return asset->convert(job, directory, options);
        }
        auto const error = create_unsupported_file_format_error(file, "Unsupported 3D model file format");
        job.add_load_error(error);
        return {};
    }();
    opened = IntrusivePointer<File>();
    if (result.get() != nullptr) {
        result->compact();
    }
    return result;
}
}
