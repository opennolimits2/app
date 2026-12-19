#pragma once

#include "engine/file_path.hpp"
#include "engine/scene_model_loading.hpp"
#include "engine/wavefront_classes.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
struct JobState;
struct Model;

struct ObjectFileExportOptions {
    std::string comment = "NL3D OBJ Export";
    bool write_materials = false;
    bool write_vertex_colors = false;
};

ObjectFileDataReference convert_model_to_object_file(JobState& job, Model* model, FilePath const& name);
void write_object_file(ObjectFileData* data, FilePath const& path, ObjectFileExportOptions const& options);
}
