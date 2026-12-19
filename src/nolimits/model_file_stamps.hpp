#pragma once

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "nolimits/final_render_model_loading.hpp"

namespace nolimits {
struct ModelFileStamps {
    FileStamp original;
    FileStamp resolved;

    bool compute(engine::FilePath const* resolved_path, engine::FilePath const* original_path);
};
}
