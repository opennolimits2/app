#pragma once

#include "engine/file_path.hpp"
#include "nolimits/script_collection.hpp"

#include <memory>
#include <string>

namespace engine {
struct ShaderProgram;
}

namespace nolimits {
struct EnvironmentCloudLayer {
    engine::FilePath texture;
    float scale = 0;
    float scroll = 0;

    std::shared_ptr<engine::ShaderProgram> cloud_layer_program() const;
};
}
