#include "nolimits/environment.hpp"

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/environment_background_layer.hpp"
#include "nolimits/environment_cloud_layer.hpp"
#include "nolimits/environment_river.hpp"
#include "nolimits/park_environment.hpp"
#include "nolimits/weather.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

namespace nolimits {
Environment::Environment() {
    reset_to_defaults();
}

void Environment::assign(Environment const& other) {
    file_path.assign(other.file_path);
    description = other.description;
    preview_path.assign(other.preview_path);
    if (this != &other) {
        objects = other.objects;
        background_layers = other.background_layers;
        rivers = other.rivers;
    }
    skybox_up.assign(other.skybox_up);
    skybox_down.assign(other.skybox_down);
    skybox_north.assign(other.skybox_north);
    skybox_south.assign(other.skybox_south);
    skybox_west.assign(other.skybox_west);
    skybox_east.assign(other.skybox_east);
    if (this != &other) {
        scripts.assign(other.scripts);
    }
    background_plants[0].path.assign(other.background_plants[0].path);
    background_plants[0].intensity = other.background_plants[0].intensity;
    background_plants[1].path.assign(other.background_plants[1].path);
    background_plants[1].intensity = other.background_plants[1].intensity;
    background_plants[2].path.assign(other.background_plants[2].path);
    background_plants[2].intensity = other.background_plants[2].intensity;
    cloud_layers[0].texture.assign(other.cloud_layers[0].texture);
    cloud_layers[0].scale = other.cloud_layers[0].scale;
    cloud_layers[0].scroll = other.cloud_layers[0].scroll;
    cloud_layers[1].texture.assign(other.cloud_layers[1].texture);
    cloud_layers[1].scale = other.cloud_layers[1].scale;
    cloud_layers[1].scroll = other.cloud_layers[1].scroll;
    sun_diffuse_color = other.sun_diffuse_color;
    sun_ambient_color = other.sun_ambient_color;
    sun_azimuth = other.sun_azimuth;
    sun_elevation = other.sun_elevation;
    moon_azimuth = other.moon_azimuth;
    moon_elevation = other.moon_elevation;
    moon_state = other.moon_state;
    moon_intensity = other.moon_intensity;
    moon_rotation = other.moon_rotation;
    fog_color = other.fog_color;
    fog_density = other.fog_density;
    latitude = other.latitude;
    longitude = other.longitude;
    month = other.month;
    day = other.day;
    hours = other.hours;
    minutes = other.minutes;
    dynamic_cloud_coverage = other.dynamic_cloud_coverage;
    rain_intensity = other.rain_intensity;
    snow_intensity = other.snow_intensity;
    wind_azimuth = other.wind_azimuth;
    wind_speed = other.wind_speed;
    overcast_intensity = other.overcast_intensity;
    thunder_intensity = other.thunder_intensity;
    background_min_height = other.background_min_height;
    background_max_height = other.background_max_height;
    background_perlin_size = other.background_perlin_size;
    background_perlin_persistence = other.background_perlin_persistence;
    background_perlin_offset_x = other.background_perlin_offset_x;
    background_perlin_offset_z = other.background_perlin_offset_z;
    background_inner_fade_slope = other.background_inner_fade_slope;
    background_outer_fade_slope = other.background_outer_fade_slope;
    skybox_upper_half = other.skybox_upper_half;
    skybox_up_down_rotated = other.skybox_up_down_rotated;
    moon_render = other.moon_render;
    sun_render = other.sun_render;
    dynamic_clouds = other.dynamic_clouds;
    weather_enabled = other.weather_enabled;
    generated_background = other.generated_background;
    dynamic_sky = other.dynamic_sky;
    dynamic_sky_upper_half = other.dynamic_sky_upper_half;
}

void Environment::reset_to_defaults() {
    description.clear();
    preview_path.clear();
    objects.clear();
    scripts.clear();
    skybox_upper_half = 1;
    skybox_up_down_rotated = 0;
    skybox_up.clear();
    skybox_down.clear();
    skybox_north.clear();
    skybox_south.clear();
    skybox_west.clear();
    skybox_east.clear();
    sun_diffuse_color = 0xffffffff;
    sun_ambient_color = 0xff666666;
    moon_render = 0;
    sun_render = 1;
    sun_azimuth = 135;
    sun_elevation = 50;
    moon_azimuth = 45;
    moon_elevation = 20;
    moon_state = 0.5f;
    moon_intensity = 1;
    moon_rotation = 0;
    fog_color = 0xffffffff;
    dynamic_sky_upper_half = 1;
    dynamic_sky = 0;
    fog_density = 0;
    latitude = 51.48f;
    longitude = 0;
    month = 6;
    day = 30;
    hours = 10;
    minutes = 0;
    cloud_layers[0].texture.clear();
    cloud_layers[0].scale = 0.8f;
    cloud_layers[0].scroll = 0.0008f;
    cloud_layers[1].texture.clear();
    cloud_layers[1].scale = 0.8f;
    cloud_layers[1].scroll = 0.0008f;
    dynamic_clouds = 0;
    weather_enabled = false;
    dynamic_cloud_coverage = 0.4f;
    rain_intensity = 0;
    snow_intensity = 0;
    wind_azimuth = 45;
    wind_speed = 8;
    overcast_intensity = 0;
    thunder_intensity = 0;
    background_min_height = 1;
    background_max_height = 1600;
    background_perlin_size = 4000;
    background_perlin_persistence = 0.55f;
    background_perlin_offset_x = 0;
    background_perlin_offset_z = 0;
    background_inner_fade_slope = 0;
    background_outer_fade_slope = 0;
    generated_background = 0;
    background_layers.clear();
    background_layers.emplace_back();
    for (auto& plant : background_plants) {
        plant.path.clear();
        plant.intensity = 0;
    }
    rivers.clear();
    file_path.clear();
}

namespace {
struct EnvironmentWriter {
    Environment const& environment;
    engine::FilePath const& base_directory;
    engine::FilePath relative;

    void add_relative_text(engine::XMLTagElement* tag, engine::FilePath const& path) {
        base_directory.relative_path_via_original(path, relative);
        tag->add_text(relative.text);
    }

    void add_path_tag(engine::XMLTagElement* parent, char const* name, engine::FilePath const& path) {
        if (path.text.empty()) {
            return;
        }
        add_relative_text(parent->add_tag_element(name), path);
    }

    void write_skybox(engine::XMLTagElement* tag) {
        if (environment.skybox_up.text.empty() && environment.skybox_down.text.empty() && environment.skybox_north.text.empty() &&
            environment.skybox_south.text.empty() && environment.skybox_west.text.empty() && environment.skybox_east.text.empty()) {
            return;
        }
        auto* skybox = tag->add_tag_element("skybox");
        skybox->add_bool_attribute("upperhalf", environment.skybox_upper_half != 0);
        skybox->add_bool_attribute("compatmode", environment.skybox_up_down_rotated != 0);
        add_path_tag(skybox, "up", environment.skybox_up);
        add_path_tag(skybox, "down", environment.skybox_down);
        add_path_tag(skybox, "north", environment.skybox_north);
        add_path_tag(skybox, "south", environment.skybox_south);
        add_path_tag(skybox, "west", environment.skybox_west);
        add_path_tag(skybox, "east", environment.skybox_east);
    }

    void write_dynamic_sky(engine::XMLTagElement* tag) {
        if (environment.dynamic_sky == 0) {
            return;
        }
        auto* sky = tag->add_tag_element("dynamicsky");
        sky->add_bool_attribute("upperhalf", environment.dynamic_sky_upper_half != 0);
        auto* location = sky->add_tag_element("location");
        location->add_double_attribute("latitude", environment.latitude);
        location->add_double_attribute("longitude", environment.longitude);
        auto* date = sky->add_tag_element("date");
        date->add_int32_attribute("month", environment.month);
        date->add_int32_attribute("day", environment.day);
        auto* time = sky->add_tag_element("time");
        time->add_int32_attribute("hours", environment.hours);
        time->add_int32_attribute("minutes", environment.minutes);
    }

    void write_sun(engine::XMLTagElement* tag) {
        auto* sun = tag->add_tag_element("sun");
        sun->add_bool_attribute("render", environment.sun_render != 0);
        auto* position = sun->add_tag_element("position");
        position->add_double_attribute("azimuth", environment.sun_azimuth);
        position->add_double_attribute("elevation", environment.sun_elevation);
        sun->add_color_tag("diffusecolor", false, environment.sun_diffuse_color);
        sun->add_color_tag("ambientcolor", false, environment.sun_ambient_color);
        sun->add_color_tag("specularcolor", false, environment.sun_diffuse_color);
    }

    void write_moon(engine::XMLTagElement* tag) {
        auto* moon = tag->add_tag_element("moon");
        moon->add_bool_attribute("render", environment.moon_render != 0);
        moon->add_double_attribute("state", environment.moon_state);
        moon->add_double_attribute("intensity", environment.moon_intensity);
        moon->add_double_attribute("rotation", environment.moon_rotation);
        auto* position = moon->add_tag_element("position");
        position->add_double_attribute("azimuth", environment.moon_azimuth);
        position->add_double_attribute("elevation", environment.moon_elevation);
    }

    void write_weather(engine::XMLTagElement* tag) {
        auto* weather = tag->add_tag_element("weather");
        auto* wind = weather->add_tag_element("wind");
        wind->add_double_attribute("azimuth", environment.wind_azimuth);
        wind->add_double_attribute("speed", environment.wind_speed);
        weather->add_tag_element("sky")->add_double_attribute("overcast", environment.overcast_intensity);
        if (environment.fog_density > 0) {
            weather->add_tag_element("fog")->add_double_attribute("density", environment.fog_density);
        }
        weather->add_color_tag("fogcolor", false, environment.fog_color);
        if (environment.rain_intensity > 0) {
            weather->add_tag_element("rain")->add_double_attribute("intensity", environment.rain_intensity);
        }
        if (environment.snow_intensity > 0) {
            weather->add_tag_element("snow")->add_double_attribute("intensity", environment.snow_intensity);
        }
        if (environment.dynamic_clouds != 0) {
            weather->add_tag_element("dynamicclouds")->add_double_attribute("coverage", environment.dynamic_cloud_coverage);
        }
        if (environment.thunder_intensity > 0) {
            weather->add_tag_element("thunder")->add_double_attribute("intensity", environment.thunder_intensity);
        }
    }

    void write_clouds(engine::XMLTagElement* tag) {
        if (environment.cloud_layers[0].texture.text.empty() && environment.cloud_layers[1].texture.text.empty()) {
            return;
        }
        auto* clouds = tag->add_tag_element("clouds");
        auto index = std::int32_t{1};
        for (auto const& layer : environment.cloud_layers) {
            if (!layer.texture.text.empty()) {
                auto name = "layer" + std::to_string(index);
                auto* layer_tag = clouds->add_tag_element_taking_name(name);
                add_relative_text(layer_tag, layer.texture);
                layer_tag->add_double_attribute("scale", layer.scale);
                layer_tag->add_double_attribute("scroll", layer.scroll);
            }
            ++index;
        }
    }

    void write_background(engine::XMLTagElement* tag) {
        if (environment.generated_background == 0) {
            return;
        }
        auto* background = tag->add_tag_element("background");
        background->add_double_attribute("minheight", environment.background_min_height);
        background->add_double_attribute("maxheight", environment.background_max_height);
        background->add_double_attribute("perlinsize", environment.background_perlin_size);
        background->add_double_attribute("perlinpersistence", environment.background_perlin_persistence);
        background->add_double_attribute("perlinoffsetx", environment.background_perlin_offset_x);
        background->add_double_attribute("perlinoffsetz", environment.background_perlin_offset_z);
        background->add_double_attribute("innerfadeslope", environment.background_inner_fade_slope);
        background->add_double_attribute("outerfadeslope", environment.background_outer_fade_slope);
        for (auto const& layer : environment.background_layers) {
            auto* layer_tag = background->add_tag_element("layer");
            auto* texture_tag = layer_tag->add_tag_element("texture");
            add_relative_text(texture_tag, layer.texture);
            texture_tag->add_double_attribute("repeats", layer.repeats);
            add_path_tag(layer_tag, "plantmask", layer.plant_mask);
            layer_tag->add_double_attribute("coverage", layer.coverage);
            layer_tag->add_double_attribute("minheight", layer.height_trapezoid.points[0]);
            layer_tag->add_double_attribute("minheightinner", layer.height_trapezoid.points[1]);
            layer_tag->add_double_attribute("maxheightinner", layer.height_trapezoid.points[2]);
            layer_tag->add_double_attribute("maxheight", layer.height_trapezoid.points[3]);
            layer_tag->add_double_attribute("minslope", layer.slope_trapezoid.points[0]);
            layer_tag->add_double_attribute("minslopeinner", layer.slope_trapezoid.points[1]);
            layer_tag->add_double_attribute("maxslopeinner", layer.slope_trapezoid.points[2]);
            layer_tag->add_double_attribute("maxslope", layer.slope_trapezoid.points[3]);
            layer_tag->add_double_attribute("noise", layer.noise);
            layer_tag->add_double_attribute("noisedetail", layer.noise_detail);
            layer_tag->add_bool_attribute("newCoverageAndNoise", true);
        }
        for (auto const& river : environment.rivers) {
            if (!river.is_valid()) {
                continue;
            }
            auto* river_tag = background->add_tag_element("river");
            river_tag->add_double_attribute("startwidth", river.start_width);
            river_tag->add_double_attribute("endwidth", river.end_width);
            river_tag->add_double_attribute("startazimuth", river.start_azimuth);
            river_tag->add_double_attribute("endazimuth", river.end_azimuth);
            river_tag->add_double_attribute("shoreslope", river.shore_slope);
        }
    }

    void write_objects(engine::XMLTagElement* tag) {
        for (auto const& object : environment.objects) {
            auto* object_tag = tag->add_tag_element("object");
            add_relative_text(object_tag, object.path);
            object_tag->add_double_attribute("azimuth", object.placement[0]);
            object_tag->add_double_attribute("distance", object.placement[1]);
            object_tag->add_double_attribute("height", object.placement[2]);
            object_tag->add_double_attribute("roty", object.placement[3]);
            object_tag->add_bool_attribute("autoheight", object.auto_height != 0);
        }
    }

    void write_background_plants(engine::XMLTagElement* tag) {
        for (auto const& plant : environment.background_plants) {
            if (plant.path.text.empty()) {
                continue;
            }
            auto* plant_tag = tag->add_tag_element("bgplant");
            add_relative_text(plant_tag, plant.path);
            plant_tag->add_double_attribute("intensity", plant.intensity);
        }
    }
};
}

bool Environment::save(engine::JobState& job, engine::FilePath const& path) {
    auto const file = engine::open_normal_file(path);
    if (file == nullptr) {
        return false;
    }
    file_path.assign(path);
    auto base_directory = path;
    base_directory.reduce_to_directory();
    EnvironmentWriter writer{.environment = *this, .base_directory = base_directory};
    engine::XMLDocument document;
    document.latin1 = false;
    auto* root = document.create_root("root");
    auto* tag = root->add_tag_element("environment");
    auto* description_tag = tag->add_tag_element("description");
    auto* preview_tag = tag->add_tag_element("preview");
    description_tag->add_text(description);
    writer.add_relative_text(preview_tag, preview_path);
    writer.write_skybox(tag);
    writer.write_dynamic_sky(tag);
    writer.write_sun(tag);
    writer.write_moon(tag);
    writer.write_weather(tag);
    writer.write_clouds(tag);
    writer.write_background(tag);
    writer.write_objects(tag);
    writer.write_background_plants(tag);
    scripts.save(job, tag, base_directory);
    document.format("  ");
    auto error = document.save(file.get());
    auto const saved = error == nullptr;
    if (!saved) {
        job.add_error_object("Cannot save environment", error);
        error.reset();
    }
    return saved;
}

std::array<engine::FilePath const*, 6> Environment::skybox_faces() const {
    return {&skybox_up, &skybox_down, &skybox_north, &skybox_south, &skybox_west, &skybox_east};
}

bool Environment::has_skybox_faces() const {
    for (auto const* face : skybox_faces()) {
        if (!face->text.empty()) {
            return true;
        }
    }
    return false;
}
}
