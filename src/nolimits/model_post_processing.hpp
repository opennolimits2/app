#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/node.hpp"

#include <cstdint>

namespace nolimits {

using NodeReference = engine::IntrusivePointer<engine::Node>;

void assign_wheel_detail_ranges(engine::Model const* model);
void remove_degenerate_meshes(engine::Model* model, engine::FilePath const* path);

}
