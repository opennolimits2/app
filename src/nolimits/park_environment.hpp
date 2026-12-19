#pragma once

#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/light.hpp"
#include "engine/moon_entity.hpp"
#include "engine/sun_entity.hpp"
#include "engine/vector.hpp"
#include "nolimits/dynamic_day_sim.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_owned_object.hpp"
#include "nolimits/sky_model.hpp"
#include "nolimits/terrain.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {


void load_sun_textures(engine::SunEntity* sun, engine::JobState& job, engine::FilePath const& path, float first_size, float second_size);
void load_moon_texture(engine::MoonEntity* moon, engine::JobState& job, engine::FilePath const& path, float first_size, float second_size);
void construct_day_sim(DynamicDaySimManager* day_sim, engine::JobState& job, Park* park, std::uint8_t flag, float first, float latitude,
                       float longitude);
}
