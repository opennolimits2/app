#pragma once

#include "engine/file_path.hpp"
#include "engine/model.hpp"

#include <cstdint>

namespace engine {

struct JobState;

}

namespace nolimits {

struct ModuleEntry;
struct PathTable;

void optimize_model_meshes(engine::Model* model, engine::FilePath const* path);
void apply_module_entry_nodes(engine::Model* model, ModuleEntry* options);
void replace_model_materials_from_directory(engine::JobState* job_state, PathTable* table, engine::FilePath const* directory, engine::Model* model,
                                            bool enabled);
void build_wheel_spin_keys(engine::Model* model, engine::FilePath const* path);

constexpr char const* FIRST_WHEEL_NAME = "AWHEEL";
constexpr char const* SECOND_WHEEL_NAME = "BWHEEL";

}
