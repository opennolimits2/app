#pragma once

#include "engine/file_path.hpp"

namespace nolimits {

struct ModelObjectNames {
    char const* singular;
    char const* plural;
};

ModelObjectNames model_object_names(engine::FilePath const* path);

}
