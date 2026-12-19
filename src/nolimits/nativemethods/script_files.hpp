#pragma once

#include "engine/file_path.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <string>

namespace nolimits::nativemethods::com::nolimitscoaster {

bool script_file_path_from_name(std::string const& name, engine::FilePath const& base_path, bool allows_hidden, bool allows_absolute,
                                engine::FilePath* path);
bool path_access_allowed(engine::FilePath const& base_path, bool restricted, engine::FilePath const& path);
engine::FilePath const* script_resource_path(engine::nlvm::VMState* state, engine::nlvm::ProtectedReference const& identifier, bool restricted);
engine::nlvm::ProtectedReference read_file_bytes(engine::FilePath const& path, engine::nlvm::VMState* state);

}
