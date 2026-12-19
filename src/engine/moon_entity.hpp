#pragma once

#include "engine/sky_item_entity.hpp"

#include <array>
#include <cstddef>
#include <memory>
#include <string>

namespace engine {
struct Shader;

struct MoonEntity : SkyItemEntity {
    MoonEntity();
    ~MoonEntity() override;
    bool name(std::string* text) override;

    std::shared_ptr<Shader> first_shader;
    std::shared_ptr<Shader> second_shader;
    float brightness = 0.5f;
    float size = -0.12566371f;
    float intensity = 0.3f;
};
}
