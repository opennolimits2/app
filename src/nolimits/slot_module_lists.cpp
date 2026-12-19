#include "nolimits/slot_module_lists.hpp"

#include "engine/file_path.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style_car_modules.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/slot_decal.hpp"
#include "nolimits/track_segment_build.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_slot_modules.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>

namespace nolimits {
SlotDecal& SlotModuleLists::emplace_logo_decal() {
    auto& decal = decals.emplace_back();
    engine::FilePath texture("logo1.png");
    decal.texture.assign_moved(texture);
    return decal;
}

void SlotModuleLists::emplace_module(engine::FilePath path) {
    emplace_module(std::move(path), engine::Vector3<float>{});
}

void SlotModuleLists::emplace_module(engine::FilePath path, engine::Vector3<float> const& translation) {
    modules.emplace_back(path, translation);
}

void SlotModuleLists::clear() {
    modules.clear();
    decals.clear();
    bolts.clear();
    beams.clear();
}

void SlotModuleLists::read_bolts(engine::XMLTagElement const* object_modules, char const* name, bool nut) {
    auto tags = object_modules->tag_elements(name);
    while (auto const* const tag = tags.next()) {
        BoltPlacement bolt;
        bolt.nut = nut;
        if (!tag->get_tag_vector3("pos", bolt.position)) {
            continue;
        }
        if (!tag->get_tag_vector3("dir", bolt.direction)) {
            continue;
        }
        auto size = 0.0;
        if (tag->get_double_attribute("size", size)) {
            bolt.size = static_cast<float>(size);
        }
        bolts.push_back(bolt);
    }
}
}
