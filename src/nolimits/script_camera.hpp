#pragma once

#include "engine/file_path.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace nolimits {

struct ExternalRideCamera;

void register_script_camera(ExternalRideCamera* camera);

struct ActionGlyph {
    engine::FilePath path;
    std::string text;
};

}
