#include "nolimits/environment_background_layer.hpp"

#include "engine/file.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/scalar_math.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/environment_cloud_layer.hpp"
#include "nolimits/environment_river.hpp"
#include "nolimits/terrain_layer_values.hpp"
#include "nolimits/weather.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>

namespace nolimits {
namespace {
constexpr std::size_t MAXIMUM_BACKGROUND_LAYERS = 0x1000;
constexpr std::size_t MAXIMUM_OBJECTS = 0x7ffffffd;
constexpr std::size_t MAXIMUM_BACKGROUND_PLANTS = 3;
constexpr float MAXIMUM_AZIMUTH = 360;
constexpr float MAXIMUM_ELEVATION = 90;
constexpr std::array<float, 4> DEFAULT_OBJECT_PLACEMENT = {0, 1087, 0, 0};

void read_flag(engine::XMLTagElement const& tag, char const* name, bool& flag) {
    auto value = false;
    if (tag.get_bool_attribute(name, value)) {
        flag = value;
    }
}

void read_flag_or_clear(engine::XMLTagElement const& tag, char const* name, bool& flag) {
    auto value = false;
    if (tag.get_bool_attribute(name, value)) {
        flag = value;
        return;
    }
    flag = false;
}

void read_clamped_unit(engine::XMLTagElement const& tag, char const* name, float& field) {
    tag.get_float_attribute(name, field);
    field = engine::unit_clamped(field);
}

void read_clamped_range(engine::XMLTagElement const& tag, char const* name, float& field, float lowest, float highest) {
    tag.get_float_attribute(name, field);
    field = engine::clamped(field, lowest, highest);
}

std::uint8_t clamped_calendar_value(engine::XMLTagElement const& tag, char const* name, std::uint8_t current, std::int32_t highest,
                                    std::int32_t lowest) {
    auto value = static_cast<std::int32_t>(current);
    tag.get_int32_attribute(name, value);
    value = std::min(value, highest);
    return static_cast<std::uint8_t>(std::max(value, lowest));
}

struct EnvironmentReader {
    Environment& environment;
    engine::JobState& job;
    engine::FilePath const& full_path;
    engine::FilePath const& base_directory;
    engine::FilePath resolved;
    std::string text;

    void read_path(engine::XMLTagElement const* tag, engine::FilePath& target) {
        if (tag == nullptr || !tag->get_text(text)) {
            return;
        }
        resolved.set_text(text.c_str());
        base_directory.resolve_relative(resolved, target);
    }

    void read_unit_value(engine::XMLTagElement const& parent, char const* tag_name, char const* name, float& field) {
        if (auto const* tag = parent.find_tag_element(tag_name)) {
            read_clamped_unit(*tag, name, field);
        }
    }

    void read_header(engine::XMLTagElement const& tag) {
        if (auto const* description_tag = tag.find_tag_element("description")) {
            description_tag->get_text(environment.description);
        }
        auto const* preview_tag = tag.find_tag_element("preview");
        if (preview_tag != nullptr && preview_tag->get_text(text)) {
            environment.preview_path.set_text(text.c_str());
            base_directory.resolve_relative(environment.preview_path, environment.preview_path);
        }
    }

    void read_layers(engine::XMLTagElement const& background) {
        auto iterator = background.tag_elements("layer");
        auto replaces_defaults = true;
        auto& layers = environment.background_layers;
        while (auto* const layer_tag = iterator.next()) {
            EnvironmentBackgroundLayer layer;
            if (auto const* texture_tag = layer_tag->find_tag_element("texture")) {
                texture_tag->get_float_attribute("repeats", layer.repeats);
                read_path(texture_tag, layer.texture);
            }
            read_path(layer_tag->find_tag_element("plantmask"), layer.plant_mask);
            layer_tag->get_float_attribute("coverage", layer.coverage);
            layer.coverage = engine::unit_clamped(layer.coverage);
            auto& heights = layer.height_trapezoid.points;
            layer_tag->get_float_attribute("minheight", heights[0]);
            auto const inner_heights_given =
                layer_tag->get_float_attribute("minheightinner", heights[1]) && layer_tag->get_float_attribute("maxheightinner", heights[2]);
            layer_tag->get_float_attribute("maxheight", heights[3]);
            auto& slopes = layer.slope_trapezoid.points;
            layer_tag->get_float_attribute("minslope", slopes[0]);
            auto const inner_slopes_given =
                layer_tag->get_float_attribute("minslopeinner", slopes[1]) && layer_tag->get_float_attribute("maxslopeinner", slopes[2]);
            layer_tag->get_float_attribute("maxslope", slopes[3]);
            layer.height_trapezoid.complete(inner_heights_given, -std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity());
            layer.slope_trapezoid.complete(inner_slopes_given, 0.0f, 90.0f);
            layer_tag->get_float_attribute("noise", layer.noise);
            layer_tag->get_float_attribute("noisedetail", layer.noise_detail);
            layer.noise = engine::unit_clamped(layer.noise);
            auto coverage_and_noise_current = false;
            if (!layer_tag->get_bool_attribute("newCoverageAndNoise", coverage_and_noise_current) || !coverage_and_noise_current) {
                TerrainLayerValues::convert_legacy_coverage_and_noise(layer.coverage, layer.noise);
            }
            if (replaces_defaults && !layers.empty()) {
                layers.clear();
                replaces_defaults = false;
            }
            if (layers.size() >= MAXIMUM_BACKGROUND_LAYERS) {
                break;
            }
            layers.emplace_back(layer);
        }
    }

    void read_rivers(engine::XMLTagElement const& background) {
        auto iterator = background.tag_elements("river");
        while (auto* const river_tag = iterator.next()) {
            EnvironmentRiver river;
            river_tag->get_float_attribute("startwidth", river.start_width);
            river_tag->get_float_attribute("endwidth", river.end_width);
            river_tag->get_float_attribute("startazimuth", river.start_azimuth);
            river_tag->get_float_attribute("endazimuth", river.end_azimuth);
            river_tag->get_float_attribute("shoreslope", river.shore_slope);
            if (!river.is_valid()) {
                engine::log_leveled(engine::LogLevel::warning, "%s\n", "Environment: Invalid settings, river will be ignored");
                continue;
            }
            environment.rivers.push_back(river);
        }
    }

    void read_background(engine::XMLTagElement const& tag) {
        auto const* background = tag.find_tag_element("background");
        if (background == nullptr) {
            return;
        }
        environment.generated_background = 1;
        background->get_float_attribute("minheight", environment.background_min_height);
        background->get_float_attribute("maxheight", environment.background_max_height);
        background->get_float_attribute("perlinsize", environment.background_perlin_size);
        background->get_float_attribute("perlinpersistence", environment.background_perlin_persistence);
        background->get_float_attribute("perlinoffsetx", environment.background_perlin_offset_x);
        background->get_float_attribute("perlinoffsetz", environment.background_perlin_offset_z);
        background->get_float_attribute("innerfadeslope", environment.background_inner_fade_slope);
        background->get_float_attribute("outerfadeslope", environment.background_outer_fade_slope);
        environment.background_perlin_persistence = engine::unit_clamped(environment.background_perlin_persistence);
        read_layers(*background);
        read_rivers(*background);
    }

    void read_objects(engine::XMLTagElement const& tag) {
        auto iterator = tag.tag_elements("object");
        while (auto* const object_tag = iterator.next()) {
            if (!object_tag->get_text(text)) {
                continue;
            }
            if (environment.objects.size() > MAXIMUM_OBJECTS) {
                break;
            }
            auto& object = environment.objects.emplace_back();
            object.placement = DEFAULT_OBJECT_PLACEMENT;
            object.auto_height = true;
            resolved.set_text(text.c_str());
            base_directory.resolve_relative(resolved, object.path);
            object_tag->get_float_attribute("azimuth", object.placement[0]);
            object_tag->get_float_attribute("distance", object.placement[1]);
            object_tag->get_float_attribute("height", object.placement[2]);
            object_tag->get_float_attribute("roty", object.placement[3]);
            read_flag(*object_tag, "autoheight", object.auto_height);
        }
    }

    void read_background_plants(engine::XMLTagElement const& tag) {
        auto iterator = tag.tag_elements("bgplant");
        auto count = std::size_t{0};
        while (auto* const plant_tag = iterator.next()) {
            auto const has_text = plant_tag->get_text(text);
            if (count >= MAXIMUM_BACKGROUND_PLANTS || !has_text) {
                continue;
            }
            auto& plant = environment.background_plants[count];
            resolved.set_text(text.c_str());
            base_directory.resolve_relative(resolved, plant.path);
            plant_tag->get_float_attribute("intensity", plant.intensity);
            ++count;
        }
    }

    void read_skybox(engine::XMLTagElement const& tag) {
        auto const* skybox = tag.find_tag_element("skybox");
        if (skybox == nullptr) {
            return;
        }
        environment.skybox_upper_half = 0;
        environment.skybox_up_down_rotated = 0;
        environment.skybox_up.clear();
        environment.skybox_down.clear();
        environment.skybox_north.clear();
        environment.skybox_south.clear();
        environment.skybox_west.clear();
        environment.skybox_east.clear();
        read_flag_or_clear(*skybox, "upperhalf", environment.skybox_upper_half);
        read_flag_or_clear(*skybox, "compatmode", environment.skybox_up_down_rotated);
        read_path(skybox->find_tag_element("up"), environment.skybox_up);
        read_path(skybox->find_tag_element("down"), environment.skybox_down);
        read_path(skybox->find_tag_element("north"), environment.skybox_north);
        read_path(skybox->find_tag_element("south"), environment.skybox_south);
        read_path(skybox->find_tag_element("west"), environment.skybox_west);
        read_path(skybox->find_tag_element("east"), environment.skybox_east);
    }

    void read_dynamic_sky(engine::XMLTagElement const& tag) {
        auto const* sky = tag.find_tag_element("dynamicsky");
        if (sky == nullptr) {
            return;
        }
        environment.dynamic_sky = 1;
        read_flag_or_clear(*sky, "upperhalf", environment.dynamic_sky_upper_half);
        if (auto const* location = sky->find_tag_element("location")) {
            read_clamped_range(*location, "latitude", environment.latitude, -MAXIMUM_ELEVATION, MAXIMUM_ELEVATION);
            read_clamped_range(*location, "longitude", environment.longitude, -MAXIMUM_AZIMUTH, MAXIMUM_AZIMUTH);
        }
        if (auto const* date = sky->find_tag_element("date")) {
            environment.month = clamped_calendar_value(*date, "month", environment.month, 12, 1);
            environment.day = clamped_calendar_value(*date, "day", environment.day, 31, 1);
        }
        if (auto const* time = sky->find_tag_element("time")) {
            environment.hours = clamped_calendar_value(*time, "hours", environment.hours, 23, 0);
            environment.minutes = clamped_calendar_value(*time, "minutes", environment.minutes, 59, 0);
        }
    }

    void read_cloud_layer(engine::XMLTagElement const& clouds, std::int32_t index, EnvironmentCloudLayer& layer) {
        auto const name = "layer" + std::to_string(index);
        auto const* layer_tag = clouds.find_tag_element(name.c_str());
        if (layer_tag == nullptr) {
            return;
        }
        read_path(layer_tag, layer.texture);
        layer_tag->get_float_attribute("scale", layer.scale);
        layer_tag->get_float_attribute("scroll", layer.scroll);
    }

    void read_clouds(engine::XMLTagElement const& tag) {
        auto const* clouds = tag.find_tag_element("clouds");
        if (clouds == nullptr) {
            return;
        }
        read_cloud_layer(*clouds, 1, environment.cloud_layers[0]);
        read_cloud_layer(*clouds, 2, environment.cloud_layers[1]);
    }

    void read_weather(engine::XMLTagElement const& tag) {
        auto const* weather = tag.find_tag_element("weather");
        if (weather == nullptr) {
            return;
        }
        environment.weather_enabled = true;
        read_unit_value(*weather, "rain", "intensity", environment.rain_intensity);
        read_unit_value(*weather, "snow", "intensity", environment.snow_intensity);
        if (auto const* wind = weather->find_tag_element("wind")) {
            wind->get_float_attribute("azimuth", environment.wind_azimuth);
            wind->get_float_attribute("speed", environment.wind_speed);
            auto const speed = environment.wind_speed;
            auto const maximum = static_cast<float>(wind_speed_from_beaufort(12.0));
            auto const limited = speed < maximum ? speed : maximum;
            environment.wind_speed = speed > 0 ? limited : 0.0f;
        }
        read_unit_value(*weather, "sky", "overcast", environment.overcast_intensity);
        if (auto const* fog = weather->find_tag_element("fog")) {
            fog->get_float_attribute("density", environment.fog_density);
        }
        read_unit_value(*weather, "thunder", "intensity", environment.thunder_intensity);
        weather->get_tag_color("fogcolor", environment.fog_color);
        if (auto const* dynamic_clouds = weather->find_tag_element("dynamicclouds")) {
            environment.dynamic_clouds = 1;
            read_clamped_unit(*dynamic_clouds, "coverage", environment.dynamic_cloud_coverage);
        }
    }

    void read_sun(engine::XMLTagElement const& tag) {
        auto const* sun = tag.find_tag_element("sun");
        if (sun == nullptr) {
            return;
        }
        read_flag(*sun, "render", environment.sun_render);
        sun->get_tag_color("diffusecolor", environment.sun_diffuse_color);
        sun->get_tag_color("ambientcolor", environment.sun_ambient_color);
        if (auto const* position = sun->find_tag_element("position")) {
            read_clamped_range(*position, "azimuth", environment.sun_azimuth, -MAXIMUM_AZIMUTH, MAXIMUM_AZIMUTH);
            read_clamped_range(*position, "elevation", environment.sun_elevation, -MAXIMUM_ELEVATION, MAXIMUM_ELEVATION);
        }
    }

    void read_moon(engine::XMLTagElement const& tag) {
        auto const* moon = tag.find_tag_element("moon");
        if (moon == nullptr) {
            return;
        }
        read_flag(*moon, "render", environment.moon_render);
        read_clamped_unit(*moon, "state", environment.moon_state);
        read_clamped_unit(*moon, "intensity", environment.moon_intensity);
        read_clamped_range(*moon, "rotation", environment.moon_rotation, -MAXIMUM_AZIMUTH, MAXIMUM_AZIMUTH);
        if (auto const* position = moon->find_tag_element("position")) {
            read_clamped_range(*position, "azimuth", environment.moon_azimuth, -MAXIMUM_AZIMUTH, MAXIMUM_AZIMUTH);
            read_clamped_range(*position, "elevation", environment.moon_elevation, -MAXIMUM_ELEVATION, MAXIMUM_ELEVATION);
        }
    }

    bool read(engine::XMLTagElement const& root) {
        auto const* tag = root.find_tag_element("environment");
        if (tag == nullptr) {
            return false;
        }
        read_header(*tag);
        read_background(*tag);
        read_objects(*tag);
        read_background_plants(*tag);
        environment.scripts.load(job, *tag, full_path);
        read_skybox(*tag);
        read_dynamic_sky(*tag);
        read_clouds(*tag);
        read_weather(*tag);
        read_sun(*tag);
        read_moon(*tag);
        return true;
    }
};
}

bool EnvironmentRiver::is_valid() const {
    return start_width > 0 && end_width > 0 && start_azimuth >= 0 && start_azimuth <= MAXIMUM_AZIMUTH && end_azimuth >= 0 &&
           end_azimuth <= MAXIMUM_AZIMUTH && shore_slope > 0;
}

bool Environment::load(engine::JobState& job, engine::FilePath const& path) {
    engine::XMLDocument document;
    engine::FilePath full_path;
    engine::FilePath base_directory;
    reset_to_defaults();
    file_path.assign(path);
    auto const file = job.open_file(path, false);
    auto loaded = false;
    if (file != nullptr) {
        full_path.assign(file->path());
        auto error = document.load(file.get());
        if (error != nullptr) {
            job.add_load_error(error);
            error.reset();
        } else {
            base_directory.assign(full_path);
            base_directory.reduce_to_directory();
            if (document.root != nullptr && document.root->name == "root") {
                EnvironmentReader reader{.environment = *this, .job = job, .full_path = full_path, .base_directory = base_directory};
                loaded = reader.read(*document.root);
            }
        }
    }
    if (!loaded) {
        reset_to_defaults();
    }
    return loaded;
}

}
