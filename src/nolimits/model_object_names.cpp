#include "nolimits/model_object_names.hpp"

#include "engine/string_tools.hpp"

#include <string>

namespace nolimits {

ModelObjectNames model_object_names(engine::FilePath const* path) {
    std::string extension;
    path->get_extension(extension);
    engine::to_lower(extension);
    if (extension == ".lwo" || extension == ".lws") {
        return {.singular = "Layer", .plural = "Layers"};
    }
    if (extension == ".3ds" || extension == ".obj") {
        return {.singular = "Object", .plural = "Objects"};
    }
    if (extension == ".dae" || extension == ".gltf") {
        return {.singular = "Mesh", .plural = "Meshes"};
    }
    if (engine::string_equals(extension, ".glb")) {
        return {.singular = "Mesh", .plural = "Meshes"};
    }
    return {.singular = "Element", .plural = "Elements"};
}

}
