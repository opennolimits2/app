#include "engine/moon_entity.hpp"

#include "engine/graph_tools.hpp"

#include <string>

namespace engine {

MoonEntity::MoonEntity() {
    target_elevation = 0.31415927f;
    target_azimuth = 3.1415927f;
    elevation = 0.31415927f;
    azimuth = 3.1415927f;
    GraphTools::direction_from_angles(direction, 0.31415927f, 3.1415927f);
}

MoonEntity::~MoonEntity() = default;

bool MoonEntity::name(std::string* text) {
    text->assign("moon");
    return true;
}

}
