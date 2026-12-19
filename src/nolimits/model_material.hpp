#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_dialog.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
struct ModelMaterial {
    std::string name;
    engine::FilePath path;
    bool user_defined;

    ModelMaterial(std::string const& new_name, engine::FilePath const& new_path, bool new_user_defined)
        : name(new_name), path(new_path), user_defined(new_user_defined) {}
};
}
