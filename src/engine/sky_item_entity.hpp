#pragma once

#include "engine/entity.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
struct SkyItemEntity : Entity {
    SkyItemEntity();
    ~SkyItemEntity() override;
    void play_begin() override;
    void play_end() override;
    virtual void apply_angles(float new_elevation, float new_azimuth);

    float target_elevation = 0;
    float target_azimuth = 0;
    Vector3<float> direction;
    float elevation = 0;
    float azimuth = 0;
    float billboard_size = 0;
    float billboard_distance = 0;

    void set_angles(float new_elevation, float new_azimuth);
    float visibility(Vector3<float> const* probe) const;
};
}
