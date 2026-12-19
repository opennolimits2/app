#include "nolimits/park_environment.hpp"

#include "engine/allege.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/cube_map.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/log_function.hpp"
#include "engine/render_moving_object.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/sky_luminance_model.hpp"
#include "nolimits/used_in_scope.hpp"
#include "nolimits/weather.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <utility>

namespace nolimits {
namespace {
constexpr std::int32_t SKYBOX_FACE_SIZE = 0x800;
constexpr std::uint8_t WHITE_THRESHOLD = 0xfd;

bool is_not_white(engine::JobState& job, engine::FilePath const& path) {
    if (path.text.empty()) {
        return false;
    }
    auto bitmap = engine::load_bitmap(job, path);
    if (bitmap.get() == nullptr) {
        return false;
    }
    engine::BitmapSize const single_pixel{.width = 1, .height = 1};
    bitmap->resize(single_pixel, true, true);
    auto const pixel = *bitmap->pixels.get();
    bitmap.reset();
    if ((pixel & 0xff) < WHITE_THRESHOLD) {
        return true;
    }
    if (((pixel >> 8) & 0xff) < WHITE_THRESHOLD) {
        return true;
    }
    return ((pixel >> 16) & 0xff) < WHITE_THRESHOLD;
}
}

void Park::create_atmosphere(engine::JobState& job) {
    sky_object.reset();
    sky_cube_map.reset();
    if (day_sim != nullptr) {
        day_sim->skybox_computation.sky_park = nullptr;
        day_sim->park = nullptr;
        day_sim.reset();
    }
    owned_object.reset();
    weather.reset();
    if (environment->weather_enabled) {
        weather.reset(new WeatherManager());
        prepare_for_play();
    }
    owned_object = std::make_unique<ParkOwnedObject>();
    if (environment->dynamic_sky != 0) {
        auto* const created =
            new DynamicDaySimManager(job, this, environment->dynamic_sky_upper_half, 0.53f, environment->latitude, environment->longitude);
        day_sim.reset(created);
        if (day_sim != nullptr) {
            day_sim->set_date(date_override_enabled ?DayAndTime{override_date[0], override_date[1], override_date[2], override_date[3]} : DayAndTime{environment->month, environment->day, environment->hours, environment->minutes});
        }
    } else if (environment->has_skybox_faces()) {
        auto dome = std::make_unique<SkyReference>();
        UsedInScope used_in;
        used_in.begin(job, environment->file_path);
        dome->load_dome(job, environment->skybox_upper_half, environment->skybox_up_down_rotated, environment->skybox_up, environment->skybox_down, environment->skybox_north,
                        environment->skybox_south, environment->skybox_west, environment->skybox_east, SKYBOX_FACE_SIZE, 1257.1428f, 0.53f);
        auto white = !job.content().has_errors;
        if (white) {
            for (auto const* face : environment->skybox_faces()) {
                if (is_not_white(job, *face)) {
                    white = false;
                    break;
                }
            }
        }
        if (white) {
            sky_cube_map = std::make_unique<engine::CubeMap>();
            bool loaded;
            {
                engine::FilePath const path("base:data/environments/cubemap-512.dds.gz");
                loaded = sky_cube_map->load(&job, path);
            }
            engine::log_verbose("White skybox detected: %d\n", static_cast<std::int32_t>(loaded ? 1 : 0));
            if (!loaded) {
                sky_cube_map.reset();
            }
        }
        sky_object = std::move(dome);
        used_in.end();
    }
    ASSERT(sun != nullptr);
    if (day_sim != nullptr) {
        return;
    }
    auto const sun_parameter = environment->has_skybox_faces() ? 0.0f : 0.7f;
    auto const& direction = sun->direction;
    auto const horizontal = std::sqrt(direction.x * direction.x + direction.z * direction.z);
    auto const zenith_angle = static_cast<double>(std::atan2(horizontal, direction.y));
    auto const zenith = std::isnan(zenith_angle) ? zenith_angle : std::fmin(zenith_angle, 0x1.8a14d57b373dfp0);
    auto* const model = owned_object->owned_state.get();
    auto const turbidity = 2.08;
    auto const azimuth = std::atan2(-sun->direction.z, sun->direction.x);
    model->update(turbidity, zenith, 0.1, static_cast<double>(azimuth), sun_parameter);
}
}
