#pragma once

#include "engine/file_path.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/slot_module_lists.hpp"

namespace nolimits {
struct SlotBuildBase {
    SlotModuleLists module_lists;
    engine::FilePath modules_path;

    ModuleEntry& add_module(engine::FilePath const& path);
    ModuleEntry& add_module(char const* path_text);
    void clear_lists();
    ModuleEntry& add_eddy_brake_module();
    void add_limiting_module();
    void add_wooden_hardware(char const* text, float depth);
};

inline ModuleEntry& SlotBuildBase::add_module(char const* path_text) {
    engine::FilePath const path(path_text);
    return add_module(path);
}
}
