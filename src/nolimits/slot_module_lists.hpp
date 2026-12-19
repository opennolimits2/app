#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/vector.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/option_names.hpp"
#include "nolimits/slot_decal.hpp"
#include "nolimits/track_slot_build.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct JobState;
struct XMLTagElement;
}

namespace nolimits {
struct SlotModuleLists {
    std::vector<ModuleEntry> modules;
    std::vector<BoltPlacement> bolts;
    std::vector<ModuleBeam> beams;
    std::vector<SlotDecal> decals;

    void clear();
    void emplace_module(engine::FilePath path);
    void emplace_module(engine::FilePath path, engine::Vector3<float> const& translation);
    SlotDecal& emplace_logo_decal();
    void load(engine::JobState& job_state, engine::FilePath const& data_folder, engine::FilePath const& path, OptionNames const* options);

private:
    void read_bolts(engine::XMLTagElement const* object_modules, char const* name, bool nut);
    void read_beams(engine::JobState& job_state, engine::XMLTagElement const* object_modules, engine::FilePath const& path, OptionNames const* options,
                    std::string& text);
};
}
