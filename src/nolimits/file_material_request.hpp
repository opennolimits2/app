#pragma once

#include "engine/file_path.hpp"
#include "nolimits/textured_material_request.hpp"

#include <cstdint>

namespace engine {
struct JobState;
}

namespace nolimits {
struct FileMaterialRequest {
    TexturedMaterialRequest textured;
    engine::FilePath bump_scale_file;
    engine::FilePath material_setup_file;

    void fill_texture_paths(engine::FilePath const& base_path, TextureFillFlag const& fill_flags);
    void read_bump_scale();
    bool read_material_setup(engine::JobState& job, std::uint32_t options);

private:
    static bool find_material_texture_file(engine::JobState& job, engine::FilePath const& base_path, char const* map_name, char const* suffix,
                                           bool directory_layout, bool numbered_variants, bool generate_missing, engine::FilePath& found_path);
};
}
