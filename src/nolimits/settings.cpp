#include "nolimits/settings.hpp"

#include "engine/allege.hpp"
#include "engine/properties.hpp"
#include "engine/renderer_factory.hpp"
#include "engine/scalar_math.hpp"
#include "engine/settings_support.hpp"
#include "engine/sound_layer.hpp"
#include "engine/system.hpp"
#include "engine/text_format.hpp"
#include "nolimits/edit_view_draw_options.hpp"
#include "nolimits/message_log.hpp"
#include "nolimits/settings_command.hpp"
#include "nolimits/settings_command_list.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace nolimits {

namespace {

constexpr std::uint8_t configurable_command = 0x2;
constexpr std::size_t DEFAULT_PATH_PREFIX_LENGTH = 13;

struct DefaultCommand {
    std::uint8_t identifier = 0;
    char const* name = nullptr;
    char const* property_key = nullptr;
    std::uint8_t key = 0;
    std::uint8_t second_key = 0;
    MouseButton button = MouseButton::none;
    std::uint8_t added_flags = 0;
    std::uint8_t removed_flags = 0;
};

constexpr std::array<DefaultCommand, 53> DEFAULT_COMMANDS = {{
    {.identifier = 0, .name = "Exit Menu", .property_key = "", .key = 1, .removed_flags = 0x2},
    {.identifier = 5, .name = "Quick Help", .property_key = "cmdquickhelp", .key = 51},
    {.identifier = 6, .name = "Open Help", .property_key = "cmdhelp", .key = 2},
    {.identifier = 15, .name = "Show Cursor", .property_key = "cmdshowcursor", .button = MouseButton::right},
    {.identifier = 41, .name = "Recenter VR HMD", .property_key = "cmdrecentervr", .key = 35},
    {.identifier = 29, .name = "Next Seat", .property_key = "cmdnextseat", .key = 62},
    {.identifier = 28, .name = "Next Car", .property_key = "cmdnextcar", .key = 61},
    {.identifier = 27, .name = "Next Train", .property_key = "cmdnexttrain", .key = 36},
    {.identifier = 25, .name = "Enter/Exit Onride View", .property_key = "cmdchangeviewtype", .key = 34},
    {.identifier = 26, .name = "Change View Mode", .property_key = "cmdchangeviewmode", .key = 32},
    {.identifier = 7, .name = "Fly Forward", .property_key = "cmdflyforward", .key = 33, .added_flags = 0x1},
    {.identifier = 8, .name = "Fly Backward", .property_key = "cmdflybackward", .key = 47, .added_flags = 0x1},
    {.identifier = 9, .name = "Fly Left", .property_key = "cmdflyleft", .key = 46, .added_flags = 0x1},
    {.identifier = 10, .name = "Fly Right", .property_key = "cmdflyright", .key = 48, .added_flags = 0x1},
    {.identifier = 11, .name = "Fly Up/Jump", .property_key = "cmdflyup", .key = 72, .added_flags = 0x1},
    {.identifier = 12, .name = "Fly Down/Crouch", .property_key = "cmdflydown", .key = 60, .added_flags = 0x1},
    {.identifier = 13, .name = "Fly Faster", .property_key = "cmdflyfaster", .key = 58},
    {.identifier = 14, .name = "Fly Slower", .property_key = "cmdflyslower", .key = 70},
    {.identifier = 42, .name = "Action (Scripts)", .property_key = "cmdaction", .button = MouseButton::left, .removed_flags = 0x2},
    {.identifier = 43, .name = "Custom0 (Scripts)", .property_key = "cmdcustom0", .key = 27},
    {.identifier = 44, .name = "Custom1 (Scripts)", .property_key = "cmdcustom1", .key = 18},
    {.identifier = 45, .name = "Custom2 (Scripts)", .property_key = "cmdcustom2", .key = 19},
    {.identifier = 46, .name = "Custom3 (Scripts)", .property_key = "cmdcustom3", .key = 20},
    {.identifier = 47, .name = "Custom4 (Scripts)", .property_key = "cmdcustom4", .key = 21},
    {.identifier = 48, .name = "Custom5 (Scripts)", .property_key = "cmdcustom5", .key = 22},
    {.identifier = 49, .name = "Custom6 (Scripts)", .property_key = "cmdcustom6", .key = 23},
    {.identifier = 50, .name = "Custom7 (Scripts)", .property_key = "cmdcustom7", .key = 24},
    {.identifier = 51, .name = "Custom8 (Scripts)", .property_key = "cmdcustom8", .key = 25},
    {.identifier = 52, .name = "Custom9 (Scripts)", .property_key = "cmdcustom9", .key = 26},
    {.identifier = 2, .name = "Pause", .property_key = "cmdpause", .key = 41},
    {.identifier = 3, .name = "Increase Sim Speed", .property_key = "cmdsimfaster", .key = 97},
    {.identifier = 4, .name = "Decrease Sim Speed", .property_key = "cmdsimslower", .key = 98},
    {.identifier = 20, .name = "Simulation Panel", .property_key = "cmdsimpanel", .key = 3},
    {.identifier = 21, .name = "Debug Info Panel", .property_key = "cmddebugpanel", .key = 4, .added_flags = 0x4},
    {.identifier = 23, .name = "Ride Control Panel", .property_key = "cmdridecontrolpanel", .key = 5},
    {.identifier = 22, .name = "Ride List Panel", .property_key = "cmdridelistpanel", .key = 6},
    {.identifier = 19, .name = "Weather Panel", .property_key = "cmdweatherpanel", .key = 7},
    {.identifier = 24, .name = "View Panel", .property_key = "cmdviewpanel", .key = 8},
    {.identifier = 30, .name = "Show Messages", .property_key = "cmdshowconsole", .key = 17},
    {.identifier = 31, .name = "Open Harness", .property_key = "cmdopenharness", .key = 94},
    {.identifier = 32, .name = "Close Harness", .property_key = "cmdcloseharness", .key = 88},
    {.identifier = 33, .name = "Open Gates", .property_key = "cmdopengates", .key = 95},
    {.identifier = 34, .name = "Close Gates", .property_key = "cmdclosegates", .key = 89},
    {.identifier = 35, .name = "Disengage Platform", .property_key = "cmdopenplatform", .key = 87},
    {.identifier = 36, .name = "Engage Platform", .property_key = "cmdraiseplatform", .key = 93},
    {.identifier = 37, .name = "Unlock Flyer Car", .property_key = "cmdunlockcar", .key = 90},
    {.identifier = 38, .name = "Lock Flyer Car", .property_key = "cmdlockcar", .key = 92},
    {.identifier = 39, .name = "Dispatch", .property_key = "cmddispatch", .key = 102},
    {.identifier = 40, .name = "Emergency Stop", .property_key = "cmdemergencystop", .key = 9},
    {.identifier = 1, .name = "Take Screenshot", .property_key = "cmdtakescreenhot", .key = 53},
    {.identifier = 16, .name = "Start/Stop Video Export", .property_key = "cmdvideoexport", .key = 40},
    {.identifier = 17, .name = "Take Poster Screenshot", .property_key = "cmdposterscreenshot", .key = 54, .added_flags = 0x4},
    {.identifier = 18, .name = "Take Cube Map Screenshot", .property_key = "cmdcubemapscreenshot", .key = 52, .added_flags = 0x4},
}};

constexpr DefaultCommand DEVELOPER_COMMAND = {
    .identifier = 53, .name = "Internal0 (Log Renderer Calls)", .property_key = "cmdinternal0", .key = 10, .removed_flags = 0x2};

std::int32_t at_most(std::int32_t value, std::uint32_t highest) {
    return static_cast<std::uint32_t>(value) > highest ? 0 : value;
}

}

namespace {

void read_edit_view(engine::Properties const& properties, EditViewSettings& view, std::int32_t index) {
    std::string key;
    std::int32_t number = 0;
    float fraction = 0;
    bool stored_value = false;
    engine::format_text(key, "editviewmode%d", index);
    if (properties.get_int32(key, number)) {
        view.mode = static_cast<EditorViewType>(at_most(number, 6));
    }
    engine::format_text(key, "splineviewmode%d", index);
    if (properties.get_int32(key, number)) {
        view.spline_view_mode = static_cast<SplineViewMode>(at_most(number, 7));
    }
    engine::format_text(key, "editviewfovy%d", index);
    if (properties.get_float(key, fraction)) {
        view.field_of_view_y = engine::clamped(fraction, 30.0f, 90.0f);
    }
    auto read_flag = [&](char const* format, bool& target) {
        engine::format_text(key, format, index);
        if (properties.get_bool(key, stored_value)) {
            target = stored_value;
        }
    };
    read_flag("grid%d", view.grid);
    read_flag("snap%d", view.snap);
    read_flag("local%d", view.local);
    read_flag("drawcontrolpoly%d", view.draw.control_polygon);
    read_flag("drawwireframetrack%d", view.draw.wireframe_track);
    read_flag("drawvertices%d", view.draw.vertices);
    read_flag("drawrollpoints%d", view.draw.roll_points);
    read_flag("drawseparators%d", view.draw.separators);
    read_flag("drawadditional%d", view.draw.additional);
    read_flag("drawoverlay%d", view.draw.overlay);
    read_flag("drawterrain2%d", view.draw.terrain);
    read_flag("drawscenery%d", view.draw.scenery);
    read_flag("drawsupports%d", view.draw.supports);
    read_flag("drawsupportnodes%d", view.draw.support_nodes);
    read_flag("drawspaths%d", view.draw.spaths);
}

}

Settings::Settings() {
    fvd.reset();
    reset();
}

float Settings::mouse_sensitivity_factor() const {
    auto const sensitivity = mouse_sensitivity;
    auto const low = sensitivity + 0.5f;
    auto const high = sensitivity + sensitivity;
    return sensitivity > 0.5f ? high : low;
}

float Settings::controller_sensitivity_factor() const {
    auto const sensitivity = controller_sensitivity;
    auto const low = sensitivity + 0.5f;
    auto const high = sensitivity + sensitivity;
    return sensitivity > 0.5f ? high : low;
}

void Settings::enforce_g_force_limit_order() {
    auto limit = positive_vertical_g_force_red_limit;
    limit = limit < positive_vertical_g_force_yellow_limit ? limit : positive_vertical_g_force_yellow_limit;
    positive_vertical_g_force_yellow_limit = limit;
    limit = limit < positive_vertical_g_force_green_limit ? limit : positive_vertical_g_force_green_limit;
    positive_vertical_g_force_green_limit = limit;
    limit = limit < negative_vertical_g_force_green_limit ? limit : negative_vertical_g_force_green_limit;
    negative_vertical_g_force_green_limit = limit;
    limit = limit < negative_vertical_g_force_yellow_limit ? limit : negative_vertical_g_force_yellow_limit;
    negative_vertical_g_force_yellow_limit = limit;
    limit = limit < negative_vertical_g_force_red_limit ? limit : negative_vertical_g_force_red_limit;
    negative_vertical_g_force_red_limit = limit;
    auto lateral = std::fabs(lateral_g_force_red_limit);
    lateral_g_force_red_limit = lateral;
    auto const yellow = std::fabs(lateral_g_force_yellow_limit);
    auto const green = std::fabs(lateral_g_force_green_limit);
    lateral = lateral < yellow ? lateral : yellow;
    lateral_g_force_yellow_limit = lateral;
    lateral = lateral < green ? lateral : green;
    lateral_g_force_green_limit = lateral;
}

void SettingsCommandList::resolve_conflicts() {
    auto const count = commands.size();
    if (count < 2) {
        return;
    }
    for (std::size_t later_index = 1; later_index != count; ++later_index) {
        auto& later = commands[later_index];
        for (std::size_t earlier_index = 0; earlier_index != later_index; ++earlier_index) {
            auto& earlier = commands[earlier_index];
            auto const later_configurable = (later.flags & configurable_command) != 0;
            auto resolve_second_key = true;
            auto const conflicting_key = later.key;
            if (conflicting_key != 0 && (earlier.key == conflicting_key || earlier.second_key == conflicting_key)) {
                if (later_configurable) {
                    later.key = later.second_key == conflicting_key ? 0 : later.second_key;
                    later.second_key = 0;
                    resolve_second_key = false;
                } else {
                    earlier.release_key(conflicting_key);
                    earlier.restore_default_key(commands, earlier.default_key);
                }
            }
            auto const conflicting_second_key = later.second_key;
            if (resolve_second_key && conflicting_second_key != 0 &&
                (earlier.key == conflicting_second_key || earlier.second_key == conflicting_second_key)) {
                if ((later.flags & configurable_command) != 0) {
                    later.second_key = 0;
                    if (later.key == conflicting_second_key) {
                        later.key = 0;
                        later.second_key = 0;
                    }
                } else {
                    earlier.release_key(conflicting_second_key);
                    earlier.restore_default_key(commands, earlier.default_second_key);
                }
            }
            auto const conflicting_button = later.button;
            if (conflicting_button == MouseButton::none || earlier.button != conflicting_button) {
                continue;
            }
            if ((later.flags & configurable_command) != 0) {
                later.button = MouseButton::none;
                continue;
            }
            earlier.button = MouseButton::none;
            auto const default_button = earlier.default_button;
            if (default_button == MouseButton::none ||
                std::ranges::any_of(commands, [&](SettingsCommand const& other) { return other.button == default_button; })) {
                continue;
            }
            earlier.button = default_button;
        }
    }
}

void Settings::load_commands(engine::Properties const& properties) {
    std::string text;
    std::vector<std::string> names;
    auto const count = static_cast<std::int32_t>(command_list.commands.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto& current = command_list.command(index);
        if ((current.flags & configurable_command) == 0 || current.property_key.empty()) {
            continue;
        }
        if (!properties.get_text_by_name(current.property_key.c_str(), text)) {
            continue;
        }
        current.clear_keys();
        engine::split_escaped(',', '\\', text.c_str(), names);
        for (auto const& name : names) {
            auto const key = key_code(name.c_str());
            if (key != 0) {
                current.add_key(key);
            }
            auto const button = button_code(name.c_str());
            if (button != MouseButton::none) {
                current.button = button;
            }
        }
    }
    command_list.resolve_conflicts();
}

void Settings::load(engine::JobState& job_state) {
    engine::FilePath settings_path;
    engine::FilePath previous_path;
    engine::Properties properties;
    std::string text;
    settings_path.assign(application_data_path());
    settings_path.append_component("nolimits2_config.xml");
    settings_path.with_suffix("_previous", previous_path);
    auto const load_flags = 1;
    if (properties.load(job_state, settings_path, load_flags, previous_path)) {
        display_mode = WindowDisplayMode::window;
        auto stored_value = false;
        if (properties.get_bool_by_name("windowmode", stored_value)) {
            if (stored_value) {
                display_mode = WindowDisplayMode::window;
            } else {
                display_mode = WindowDisplayMode::exclusive_fullscreen;
                stored_value = false;
                if (properties.get_bool_by_name("borderlessmode", stored_value) && stored_value) {
                    display_mode = WindowDisplayMode::borderless_fullscreen;
                }
            }
        }
        if (borderless_instead_of_windowed() && display_mode == WindowDisplayMode::exclusive_fullscreen) {
            display_mode = WindowDisplayMode::borderless_fullscreen;
        }
        properties.get_int32_by_name("width", width);
        properties.get_int32_by_name("height", height);
        properties.get_int32_by_name("bpp", bits_per_pixel);
        properties.get_int32_by_name("refreshrate", refresh_rate);
        if (std::int32_t percent = 0; properties.get_int32_by_name("renderscale", percent) && percent >= 50 && percent <= 100) {
            render_scale = static_cast<std::uint8_t>(percent);
        }
        properties.get_bool_by_name("vertsync", vertical_sync);
        properties.get_bool_by_name("limitframerate", limit_frame_rate);
        properties.get_int32_by_name("limitframeratefps", limit_frame_rate_fps);
        properties.get_bool_by_name("depthoffield", depth_of_field);
        properties.get_bool_by_name("depthoffieldmanualmode", depth_of_field_manual_mode);
        properties.get_bool_by_name("bloomeffect", bloom_effect);
        properties.get_bool_by_name("bloomeffect_vr", bloom_effect_vr);
        properties.get_bool_by_name("sunshafts", sun_shafts);
        properties.get_bool_by_name("ssao", ssao);
        properties.get_bool_by_name("ssao_vr", ssao_vr);
        properties.get_float_by_name("depthoffieldintensity", depth_of_field_intensity);
        depth_of_field_intensity = engine::clamped(depth_of_field_intensity, 0.0f, 1.0f);
        properties.get_float_by_name("depthoffieldmanualdist", depth_of_field_manual_distance);
        depth_of_field_manual_distance = engine::clamped(depth_of_field_manual_distance, 0.0f, 1.0f);
        limit_frame_rate_fps = engine::clamped(limit_frame_rate_fps, 10, 1000);
        if (vertical_sync) {
            limit_frame_rate = false;
        }
        std::int32_t number = 0;
        float fraction = 0;
        if (properties.get_int32_by_name("fsaa", number)) {
            fsaa = static_cast<AntialiasingMode>(static_cast<std::uint32_t>(number) < 7 ? number : 1);
        }
        if (properties.get_int32_by_name("units", number)) {
            imperial_units = number > 0;
        }
        if (properties.get_float_by_name("gridsize", fraction)) {
            grid_size = engine::clamped(fraction, 0.001f, 1000.0f);
        }
        properties.get_color_by_name("editorbackgroundcolor", editor_background_color);
        editor_background_color.set_alpha(0xff);
        if (properties.get_int32_by_name("postermultiple", number)) {
            poster_multiple = static_cast<std::uint8_t>(engine::clamped(number, 1, 8));
        }
        if (properties.get_int32_by_name("posterquality", number)) {
            poster_quality = static_cast<PosterQuality>(engine::clamped(number, 0, 3));
        }
        if (properties.get_int32_by_name("cubescreenshotmaxsize", number)) {
            cube_screenshot_maximum_size = static_cast<std::uint16_t>(engine::clamped(number, 1, 2048));
        }
        if (properties.get_int32_by_name("cubescreenshotfilterpasses", number)) {
            cube_screenshot_filter_passes = static_cast<std::uint16_t>(engine::clamped(number, 0, 1000));
        }
        properties.get_bool_by_name("transpscreenshots", transparent_screenshots);
        properties.get_bool_by_name("highlodscreenshots", high_lod_screenshots);
        properties.get_bool_by_name("highlodvideoexport", high_lod_video_export);
        properties.get_bool_by_name("autocheckforupdates", auto_check_for_updates);
        properties.get_bool_by_name("autocheckforupdateshaslasttime", auto_check_for_updates_has_last_time);
        properties.get_int64_by_name("autocheckforupdateslasttime", auto_check_for_updates_last_time);
        if (properties.get_int32_by_name("texfilter", number)) {
            texture_filter = static_cast<std::uint8_t>(engine::clamped(number, 0, 255));
        }
        if (properties.get_int32_by_name("shadowquality", number)) {
            shadow_quality = static_cast<std::uint8_t>(engine::clamped(number, 0, 4));
        }
        properties.get_bool_by_name("consoleopened", console_opened);
        properties.get_bool_by_name("rideviewshakes", ride_view_shakes);
        properties.get_bool_by_name("rideviewsprings", ride_view_springs);
        properties.get_bool_by_name("rideviewlookahead", ride_view_look_ahead);
        properties.get_bool_by_name("flyviewclip", fly_view_clip);
        properties.get_bool_by_name("autoswitchnearestride", auto_switch_nearest_ride);
        properties.get_bool_by_name("lensflares", lens_flares);
        properties.get_bool_by_name("chromaticabberationeffect", chromatic_aberration_effect);
        if (auto const* device = properties.find_by_name("openaldevice_ex")) {
            openal_device = *device;
        }
        properties.get_float_by_name("daycyclelength", day_cycle_length);
        properties.get_float_by_name("latitude", latitude);
        properties.get_float_by_name("longitude", longitude);
        properties.get_bool_by_name("daycycleusecurrenttime", day_cycle_use_current_time);
        properties.get_bool_by_name("daycycleusecurrentdate", day_cycle_use_current_date);
        properties.get_bool_by_name("daycyclecustomlocation", day_cycle_custom_location);
        properties.get_double_by_name("fvdstallspeed", fvd.stall_speed);
        fvd.stall_speed = engine::clamped(fvd.stall_speed, 0.0, 27.77777777777778);
        properties.get_double_by_name("fvdminvertg", fvd.minimum_vertical_g_force);
        fvd.minimum_vertical_g_force = engine::clamped(fvd.minimum_vertical_g_force, -8.0, 0.0);
        properties.get_double_by_name("fvdmaxvertg", fvd.maximum_vertical_g_force);
        fvd.maximum_vertical_g_force = engine::clamped(fvd.maximum_vertical_g_force, 0.0, 8.0);
        properties.get_double_by_name("fvdminhorzg", fvd.minimum_horizontal_g_force);
        fvd.minimum_horizontal_g_force = engine::clamped(fvd.minimum_horizontal_g_force, -8.0, 0.0);
        properties.get_double_by_name("fvdmaxhorzg", fvd.maximum_horizontal_g_force);
        fvd.maximum_horizontal_g_force = engine::clamped(fvd.maximum_horizontal_g_force, 0.0, 8.0);
        properties.get_double_by_name("fvdminrellrol", fvd.minimum_relative_roll);
        fvd.minimum_relative_roll = engine::clamped(fvd.minimum_relative_roll, -1000.0, -0.1);
        properties.get_double_by_name("fvdmaxrellrol", fvd.maximum_relative_roll);
        fvd.maximum_relative_roll = engine::clamped(fvd.maximum_relative_roll, 0.1, 1000.0);
        properties.get_double_by_name("fvdminabsroll", fvd.minimum_absolute_roll);
        fvd.minimum_absolute_roll = engine::clamped(fvd.minimum_absolute_roll, -360.0, -0.1);
        properties.get_double_by_name("fvdmaxabsroll", fvd.maximum_absolute_roll);
        fvd.maximum_absolute_roll = engine::clamped(fvd.maximum_absolute_roll, 0.1, 360.0);
        properties.get_int32_by_name("fvdsamplingfreq", fvd.sampling_frequency);
        fvd.sampling_frequency = engine::clamped(fvd.sampling_frequency, 50, 1000);
        number = static_cast<std::int32_t>(fvd.vertical_spline_type);
        properties.get_int32_by_name("fvdvertsplinetype", number);
        fvd.vertical_spline_type = static_cast<SplineInterpolationType>(engine::clamped(number, 0, 2));
        number = static_cast<std::int32_t>(fvd.horizontal_spline_type);
        properties.get_int32_by_name("fvdhorzsplinetype", number);
        fvd.horizontal_spline_type = static_cast<SplineInterpolationType>(engine::clamped(number, 0, 2));
        number = static_cast<std::int32_t>(fvd.roll_spline_type);
        properties.get_int32_by_name("fvdrollsplinetype", number);
        fvd.roll_spline_type = static_cast<SplineInterpolationType>(engine::clamped(number, 0, 2));
        properties.get_float_by_name("fvdtransparency", fvd.transparency);
        fvd.transparency = engine::clamped(fvd.transparency, 0.0f, 1.0f);
        properties.get_bool_by_name("fvdabsroll", fvd.absolute_roll);
        properties.get_bool_by_name("fvdconstantspeed", fvd.constant_speed);
        if (properties.get_int32_by_name("soundvolume", number)) {
            sound_volume = static_cast<std::uint16_t>(engine::clamped(number, 0, 0xffff));
        }
        if (properties.get_int32_by_name("musicvolume", number)) {
            music_volume = static_cast<std::uint16_t>(engine::clamped(number, 0, 0xffff));
        }
        properties.get_bool_by_name("soundeafx", sound_eax);
        if (properties.get_int32_by_name("soundhrtf", number)) {
            sound_hrtf = static_cast<engine::HrtfMode>(engine::clamped(number, 0, 2));
        }
        if (properties.get_int32_by_name("soundhrtf_vr", number)) {
            sound_hrtf_vr = static_cast<engine::HrtfMode>(engine::clamped(number, 0, 2));
        }
        if (properties.get_int32_by_name("aspectmode", number)) {
            aspect_mode = static_cast<AspectRatio>(1 <= number && number <= 4 ? number : 0);
        }
        if (properties.get_int32_by_name("videoexportframerate", number) && static_cast<std::uint32_t>(number) <= 9) {
            video_export_frame_rate = number;
        }
        if (properties.get_int32_by_name("videoexportinterlace", number) && static_cast<std::uint32_t>(number) <= 2) {
            video_export_interlace = static_cast<VideoInterlaceMode>(number);
        }
        if (properties.get_int32_by_name("videoexportformat", number) && static_cast<std::uint32_t>(number) <= 4) {
            video_export_format = static_cast<VideoExportFormat>(number);
        }
        if (properties.get_int32_by_name("videoexporttype", number) && static_cast<std::uint32_t>(number) <= 1) {
            video_export_type = static_cast<VideoExportType>(number);
        }
        properties.get_int32_by_name("videoexportwidth", video_export_width);
        properties.get_int32_by_name("videoexportheight", video_export_height);
        properties.get_float_by_name("videoexportaspect", video_export_aspect);
        properties.get_float_by_name("videoexportjpegqual", video_export_jpeg_quality);
        video_export_jpeg_quality = engine::clamped(video_export_jpeg_quality, 0.0f, 1.0f);
        properties.get_bool_by_name("videoexportmotionblur", video_export_motion_blur);
        properties.get_int32_by_name("videoexportmotionblursamples", video_export_motion_blur_samples);
        video_export_motion_blur_samples = engine::clamped(video_export_motion_blur_samples, 2, 32);
        properties.get_float_by_name("videoexportmotionblurexposure", video_export_motion_blur_exposure);
        video_export_motion_blur_exposure = engine::clamped(video_export_motion_blur_exposure, 0.0f, 1.0f);
        properties.get_bool_by_name("fontsmoothingenabled", font_smoothing_enabled);
        properties.get_bool_by_name("telemetryserverenable", telemetry_server_enable);
        number = telemetry_server_port;
        properties.get_int32_by_name("telemetryserverport", number);
        telemetry_server_port = static_cast<std::uint16_t>(engine::clamped(number, 0x400, 0xffff));
        if (properties.get_int32_by_name("mousewheelmode", number) && static_cast<std::uint32_t>(number) <= 1) {
            mouse_wheel_mode = static_cast<MouseWheelMode>(number);
        }
        if (properties.get_int32_by_name("smoothscrolling", number) && static_cast<std::uint32_t>(number) <= 3) {
            smooth_scrolling = static_cast<SmoothScrolling>(number);
        }
        if (properties.get_int32_by_name("interfacescale", number) && number >= 1 && number <= 7) {
            interface_scale = static_cast<std::uint8_t>(number);
        }
        if (properties.get_int32_by_name("guitheme", number) && static_cast<std::uint32_t>(number) <= 2) {
            gui_theme = static_cast<GuiTheme>(number);
        }
        if (properties.get_int32_by_name("errorsandwarnings", number) && static_cast<std::uint32_t>(number) <= 2) {
            errors_and_warnings = static_cast<MessageWindowPolicy>(number);
        }
        if (properties.get_text_by_name("screenshotpath", text)) {
            screenshot_path.set_text(text.c_str());
        }
        if (properties.get_text_by_name("videoexportpath", text)) {
            video_export_path.set_text(text.c_str());
        }
        if (properties.get_text_by_name("devdatapath", text)) {
            development_data_path.set_text(text.c_str());
        }
        if (properties.get_text_by_name("graphicsapi", text)) {
            graphics_api = engine::RendererFactory::backend_named(text);
        }
        for (std::int32_t index = 0; index < static_cast<std::int32_t>(edit_views.size()); ++index) {
            read_edit_view(properties, edit_views[static_cast<std::size_t>(index)], index);
        }
        if (properties.get_int32_by_name("splittermode", number)) {
            splitter_mode = static_cast<engine::gui::SplitterMode>((static_cast<std::uint32_t>(number) & 0x800000f8u) != 0 ? 0 : number);
        }
        if (properties.get_int32_by_name("pickingarea", number)) {
            picking_area = static_cast<std::uint16_t>(number < 2 ? 1 : (static_cast<std::uint32_t>(number) > 99 ? 100 : number));
        } else {
            picking_area = 10;
        }
        undo_levels = properties.get_int32_by_name("numundolevels", number) ? engine::clamped(number, 0, 1000000) : 20;
        snap_distance = properties.get_float_by_name("snapdistance", fraction)
                            ? static_cast<double>(engine::clamped(fraction, 0.0f, std::numeric_limits<float>::max()))
                            : 0.1;
        properties.get_float_by_name("editorflyspeed0", fly_speed);
        properties.get_float_by_name("editorflyspeed1", fast_fly_speed);
        properties.get_float_by_name("editorflyspeed2", slow_fly_speed);
        fly_speed = engine::clamped(fly_speed, 0.01f, 100.0f);
        fast_fly_speed = engine::clamped(fast_fly_speed, 0.01f, 100.0f);
        slow_fly_speed = engine::clamped(slow_fly_speed, 0.01f, 100.0f);
        snap_angle = properties.get_float_by_name("snapangle", fraction) ? engine::clamped(fraction, 0.0f, std::numeric_limits<float>::max()) : 1.0f;
        properties.get_float_by_name("ridepanelalpha", ride_panel_alpha);
        ride_panel_alpha = engine::clamped(ride_panel_alpha, 0.3f, 1.0f);
        properties.get_float_by_name("radiuscombsize", radius_comb_size);
        radius_comb_size = engine::clamped(radius_comb_size, 0.0f, 1.0f);
        properties.get_float_by_name("speedcombsize", speed_comb_size);
        speed_comb_size = engine::clamped(speed_comb_size, 0.0f, 1.0f);
        properties.get_float_by_name("vertgforcecombsize", vertical_g_force_comb_size);
        vertical_g_force_comb_size = engine::clamped(vertical_g_force_comb_size, 0.0f, 1.0f);
        properties.get_float_by_name("horzgforcecombsize", horizontal_g_force_comb_size);
        horizontal_g_force_comb_size = engine::clamped(horizontal_g_force_comb_size, 0.0f, 1.0f);
        properties.get_float_by_name("timecombsize", time_comb_size);
        time_comb_size = engine::clamped(time_comb_size, 0.0f, 1.0f);
        properties.get_float_by_name("posvertgforceredlimit", positive_vertical_g_force_red_limit);
        properties.get_float_by_name("posvertgforceyellowlimit", positive_vertical_g_force_yellow_limit);
        properties.get_float_by_name("posvertgforcegreenlimit", positive_vertical_g_force_green_limit);
        properties.get_float_by_name("negvertgforcegreenlimit", negative_vertical_g_force_green_limit);
        properties.get_float_by_name("negvertgforceyellowlimit", negative_vertical_g_force_yellow_limit);
        properties.get_float_by_name("negvertgforceredlimit", negative_vertical_g_force_red_limit);
        properties.get_float_by_name("latgforceredlimit", lateral_g_force_red_limit);
        properties.get_float_by_name("latgforceyellowlimit", lateral_g_force_yellow_limit);
        properties.get_float_by_name("latgforcegreenlimit", lateral_g_force_green_limit);
        properties.get_bool_by_name("smoothgforcecolors", smooth_g_force_colors);
        enforce_g_force_limit_order();
        properties.get_bool_by_name("xinputvibrationeffects", xinput_vibration_effects);
        properties.get_float_by_name("xinputvibrationeffectsstrength", xinput_vibration_effects_strength);
        xinput_vibration_effects_strength = engine::clamped(xinput_vibration_effects_strength, 0.0f, 1.0f);
        properties.get_bool_by_name("mouseinverty", mouse_invert_y);
        properties.get_bool_by_name("quickexitwithescape", quick_exit_with_escape);
        properties.get_float_by_name("mousesensitivity", mouse_sensitivity);
        mouse_sensitivity = engine::clamped(mouse_sensitivity, 0.0f, 1.0f);
        properties.get_float_by_name("controllersensitivity", controller_sensitivity);
        controller_sensitivity = engine::clamped(controller_sensitivity, 0.0f, 1.0f);
        if (properties.get_int32_by_name("vrvignettesize", number)) {
            vr_vignette_size = static_cast<std::uint8_t>(engine::clamped(number, 0, 10));
        }
        properties.get_float_by_name("vrcomfort2", vr_comfort2);
        vr_comfort2 = engine::clamped(vr_comfort2, 0.0f, 1.0f);
        properties.get_float_by_name("vrcomfort3", vr_comfort3);
        vr_comfort3 = engine::clamped(vr_comfort3, 0.0f, 1.0f);
        properties.get_float_by_name("vrcomfort4", vr_comfort4);
        vr_comfort4 = engine::clamped(vr_comfort4, 0.0f, 1.0f);
        if (properties.get_int32_by_name("vrcomfort5", number)) {
            vr_comfort5 = number > 0;
        }
        if (properties.get_int32_by_name("vrcomfort6", number)) {
            vr_comfort6 = number > 0;
        }
        if (properties.get_int32_by_name("vrcomfort7", number)) {
            vr_comfort7 = static_cast<std::uint8_t>(engine::clamped(number, 0, 4));
        }
        if (properties.get_int32_by_name("vrcomfort8", number)) {
            vr_comfort8 = static_cast<std::uint8_t>(engine::clamped(number, 0, 4));
        }
        properties.get_double_by_name("formulaelementminvertexdist", formula_element_minimum_vertex_distance);
        formula_element_minimum_vertex_distance = engine::clamped(formula_element_minimum_vertex_distance, 0.5, 20.0);
        properties.get_double_by_name("forcevectorminvertexdist", force_vector_minimum_vertex_distance);
        force_vector_minimum_vertex_distance = engine::clamped(force_vector_minimum_vertex_distance, 0.5, 20.0);
        auto degrees = static_cast<float>(field_of_view_degrees);
        if (timedemo_mode()) {
            degrees = 60.0f;
        } else {
            properties.get_float_by_name("fovangle", degrees);
        }
        auto const clamped_degrees = engine::clamped(degrees, 30.0f, 90.0f);
        auto const rounding = !(clamped_degrees >= 0.0f) ? -0.49999988f : 0.5f;
        field_of_view_degrees = static_cast<std::int32_t>(clamped_degrees + rounding);
        field_of_view_radians = static_cast<float>(static_cast<double>(field_of_view_degrees) * 0.017453292519943295);
        if (properties.get_int32_by_name("loddistance", number)) {
            lod_distance = static_cast<LevelOfDetailDistance>(engine::clamped(number, 0, 4));
        }
        if (properties.get_int32_by_name("backgroundqual", number)) {
            background_quality = static_cast<BackgroundQuality>(engine::clamped(number, 0, 2));
        }
        if (properties.get_int32_by_name("textureresolution", number)) {
            texture_resolution = static_cast<TextureResolution>(engine::clamped(number, 0, 3));
        }
        if (properties.get_int32_by_name("lightshaftqual", number)) {
            light_shaft_quality = static_cast<LightShaftQuality>(engine::clamped(number, 0, 2));
        }
        std::string default_path_name;
        engine::FilePath default_path;
        for (auto const& [key, value] : properties.values) {
            if (key.size() < DEFAULT_PATH_PREFIX_LENGTH) {
                continue;
            }
            text = key;
            text.erase(DEFAULT_PATH_PREFIX_LENGTH, text.size() - DEFAULT_PATH_PREFIX_LENGTH);
            if (text != "defaultpath::") {
                continue;
            }
            default_path_name.assign(key.c_str() + DEFAULT_PATH_PREFIX_LENGTH);
            default_path.set_text(value.c_str());
            auto found = false;
            for (auto& entry : default_paths) {
                if (entry.name == default_path_name) {
                    entry.path.assign(default_path);
                    found = true;
                    break;
                }
            }
            if (found) {
                continue;
            }
            auto& added = default_paths.emplace_back();
            added.name = default_path_name;
            added.path.assign(default_path);
        }
        properties.get_int32_by_name("winx", window_x);
        properties.get_int32_by_name("winy", window_y);
        properties.get_int32_by_name("winw", window_width);
        properties.get_int32_by_name("winh", window_height);
        if (properties.get_int32_by_name("winstate", number)) {
            window_state = static_cast<engine::WindowState>(at_most(number, 2));
        }
        if (properties.get_text_by_name("filestodelete", text) && !text.empty()) {
            files_to_delete.clear();
            engine::parse_file_paths(text, false, false, files_to_delete);
        }
        load_commands(properties);
    }
}

void Settings::reset() {
    display_mode = WindowDisplayMode::window;
    fsaa = AntialiasingMode::off;
    sound_hrtf = engine::HrtfMode::automatic;
    sound_hrtf_vr = engine::HrtfMode::on;
    width = 800;
    height = 600;
    bits_per_pixel = 32;
    refresh_rate = 0;
    depth_of_field = false;
    depth_of_field_manual_mode = false;
    depth_of_field_intensity = 0.5f;
    depth_of_field_manual_distance = 0.0f;
    render_scale = 100;
    vertical_sync = false;
    limit_frame_rate = true;
    bloom_effect = true;
    bloom_effect_vr = false;
    sun_shafts = true;
    ssao = true;
    ssao_vr = false;
    limit_frame_rate_fps = 100;
    imperial_units = false;
    texture_filter = 0;
    grid_size = 1.0f;
    editor_background_color.channels = 0xff41342c;
    shadow_quality = 4;
    sound_volume = 0xffff;
    music_volume = 0xffff;
    sound_eax = true;
    aspect_mode = AspectRatio::automatic;
    video_export_interlace = VideoInterlaceMode::progressive;
    video_export_type = VideoExportType::standard_2d;
    video_export_width = 320;
    video_export_height = 240;
    video_export_aspect = 1.0f;
    video_export_jpeg_quality = 0.95f;
    video_export_format = VideoExportFormat::mov_png;
    video_export_frame_rate = 0;
    video_export_motion_blur = false;
    high_lod_video_export = true;
    video_export_motion_blur_exposure = 0.5f;
    video_export_motion_blur_samples = 8;
    font_smoothing_enabled = true;
    graphics_api = engine::RendererBackend::automatic;
    interface_scale = 1;
    unpersisted_after_depth_of_field_manual_mode = false;
    telemetry_server_enable = false;
    telemetry_server_port = 15151;
    mouse_wheel_mode = MouseWheelMode::zoom;
    smooth_scrolling = SmoothScrolling::medium;
    gui_theme = GuiTheme::automatic;
    errors_and_warnings = MessageWindowPolicy::no_package_warnings;
    console_opened = false;
    transparent_screenshots = false;
    ride_view_shakes = true;
    ride_view_springs = true;
    ride_view_look_ahead = true;
    fly_view_clip = false;
    auto_switch_nearest_ride = true;
    lens_flares = true;
    chromatic_aberration_effect = false;
    poster_multiple = 4;
    poster_quality = PosterQuality::medium;
    high_lod_screenshots = true;
    auto_check_for_updates = true;
    auto_check_for_updates_has_last_time = false;
    auto_check_for_updates_last_time = 0;
    cube_screenshot_maximum_size = 512;
    cube_screenshot_filter_passes = 0;
    window_x = 0;
    window_y = 0;
    window_width = 0;
    window_height = 0;
    window_state = engine::WindowState::normal;
    edit_views[0].mode = EditorViewType::top;
    edit_views[1].mode = EditorViewType::front;
    edit_views[2].mode = EditorViewType::left;
    edit_views[3].mode = EditorViewType::perspective;
    splitter_mode = engine::gui::SplitterMode::single;
    picking_area = 10;
    undo_levels = 20;
    snap_angle = 1.0f;
    snap_distance = 0.1;
    fly_speed = 20.0f;
    fast_fly_speed = 40.0f;
    slow_fly_speed = 10.0f;
    language.assign("english");
    openal_device.clear();
    default_paths.clear();
    video_export_path.clear();
    screenshot_path.clear();
    development_data_path.clear();
    day_cycle_use_current_time = false;
    day_cycle_use_current_date = false;
    day_cycle_custom_location = false;
    field_of_view_radians = engine::radians(60.0f);
    ride_panel_alpha = 1.0f;
    field_of_view_degrees = 60;
    formula_element_minimum_vertex_distance = 2.0;
    force_vector_minimum_vertex_distance = 2.0;
    vertical_g_force_comb_size = 0.3f;
    horizontal_g_force_comb_size = 0.3f;
    time_comb_size = 0.5f;
    day_cycle_length = 60.0f;
    latitude = 51.48f;
    longitude = 0.0f;
    positive_vertical_g_force_red_limit = 5.5f;
    positive_vertical_g_force_yellow_limit = 4.5f;
    positive_vertical_g_force_green_limit = 1.0f;
    negative_vertical_g_force_green_limit = 0.0f;
    negative_vertical_g_force_yellow_limit = -1.5f;
    negative_vertical_g_force_red_limit = -2.0f;
    lateral_g_force_red_limit = 2.0f;
    lateral_g_force_yellow_limit = 1.5f;
    lateral_g_force_green_limit = 0.0f;
    radius_comb_size = 0.3f;
    speed_comb_size = 0.3f;
    smooth_g_force_colors = true;
    lod_distance = LevelOfDetailDistance::normal;
    background_quality = BackgroundQuality::medium;
    texture_resolution = TextureResolution::high;
    light_shaft_quality = LightShaftQuality::medium;
    mouse_invert_y = false;
    quick_exit_with_escape = false;
    xinput_vibration_effects = true;
    vr_vignette_size = 0;
    xinput_vibration_effects_strength = 0.7f;
    mouse_sensitivity = 0.5f;
    controller_sensitivity = 0.5f;
    vr_comfort2 = 0.0f;
    vr_comfort3 = 1.0f;
    vr_comfort4 = 1.0f;
    vr_comfort5 = false;
    vr_comfort6 = false;
    vr_comfort7 = 2;
    vr_performance_hud = false;
    vr_comfort8 = 2;
    fvd.stall_speed = 0.8333333333333333;
    fvd.minimum_vertical_g_force = -1.0;
    fvd.maximum_vertical_g_force = 5.0;
    fvd.minimum_horizontal_g_force = -2.0;
    fvd.maximum_absolute_roll = 360.0;
    fvd.sampling_frequency = 200;
    fvd.transparency = 0.3f;
    fvd.maximum_relative_roll = 100.0;
    fvd.minimum_absolute_roll = -360.0;
    fvd.maximum_horizontal_g_force = 2.0;
    fvd.minimum_relative_roll = -100.0;
    fvd.vertical_spline_type = SplineInterpolationType::hermite;
    fvd.horizontal_spline_type = SplineInterpolationType::hermite;
    fvd.roll_spline_type = SplineInterpolationType::hermite;
    fvd.absolute_roll = false;
    fvd.constant_speed = false;
    command_list.commands.clear();
    auto add_default = [&](DefaultCommand const& entry) {
        auto& added = command_list.add_command({
            .name = entry.name,
            .property_key = entry.property_key,
            .identifier = entry.identifier,
            .key = entry.key,
            .second_key = entry.second_key,
            .button = entry.button,
            .default_key = entry.key,
            .default_second_key = entry.second_key,
            .default_button = entry.button,
            .flags = configurable_command,
        });
        added.flags = static_cast<std::uint8_t>((added.flags | entry.added_flags) & ~entry.removed_flags);
    };
    for (auto const& entry : DEFAULT_COMMANDS) {
        add_default(entry);
    }
    if (developer_mode()) {
        add_default(DEVELOPER_COMMAND);
    }
}

void Settings::save_commands(engine::Properties& properties) const {
    std::string text;
    std::vector<std::string> names;
    auto const& commands = command_list.commands;
    auto const count = static_cast<std::int32_t>(commands.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto const position = static_cast<std::size_t>(index);
        ASSERT_VECTOR_INDEX(position, commands.size());
        auto const& current = commands[position];
        if ((current.flags & configurable_command) == 0 || current.property_key.empty()) {
            continue;
        }
        names.clear();
        if (current.key != 0) {
            if (auto const* name = key_name(current.key)) {
                names.emplace_back(name);
            }
        }
        if (current.second_key != 0) {
            if (auto const* name = key_name(current.second_key)) {
                names.emplace_back(name);
            }
        }
        if (current.button != MouseButton::none) {
            if (auto const* name = button_name(current.button)) {
                names.emplace_back(name);
            }
        }
        engine::join_escaped(',', '\\', names, text);
        properties.set_string(current.property_key, text);
    }
}

void Settings::write_properties(engine::Properties& properties) const {
    std::string key;
    properties.set_bool_by_name("windowmode", display_mode != WindowDisplayMode::borderless_fullscreen && display_mode != WindowDisplayMode::exclusive_fullscreen);
    properties.set_bool_by_name("borderlessmode", display_mode == WindowDisplayMode::borderless_fullscreen);
    properties.set_int32_by_name("width", width);
    properties.set_int32_by_name("height", height);
    properties.set_int32_by_name("bpp", bits_per_pixel);
    properties.set_int32_by_name("refreshrate", refresh_rate);
    properties.set_bool_by_name("vertsync", vertical_sync);
    properties.set_int32_by_name("renderscale", render_scale);
    properties.set_bool_by_name("bloomeffect", bloom_effect);
    properties.set_bool_by_name("bloomeffect_vr", bloom_effect_vr);
    properties.set_bool_by_name("sunshafts", sun_shafts);
    properties.set_bool_by_name("ssao", ssao);
    properties.set_bool_by_name("ssao_vr", ssao_vr);
    properties.set_bool_by_name("depthoffield", depth_of_field);
    properties.set_bool_by_name("depthoffieldmanualmode", depth_of_field_manual_mode);
    properties.set_double_by_name("depthoffieldintensity", depth_of_field_intensity);
    properties.set_double_by_name("depthoffieldmanualdist", depth_of_field_manual_distance);
    properties.set_bool_by_name("limitframerate", limit_frame_rate);
    properties.set_int32_by_name("limitframeratefps", limit_frame_rate_fps);
    properties.set_int32_by_name("fsaa", static_cast<std::int32_t>(fsaa));
    properties.set_int32_by_name("units", imperial_units);
    properties.set_double_by_name("gridsize", grid_size);
    if (editor_background_color.channels != 0xff41342c) {
        properties.set_color_by_name("editorbackgroundcolor", editor_background_color);
    }
    properties.set_int32_by_name("texfilter", texture_filter);
    properties.set_int32_by_name("shadowquality", shadow_quality);
    properties.set_string_by_name("openaldevice_ex", openal_device);
    properties.set_int32_by_name("soundvolume", sound_volume);
    properties.set_int32_by_name("musicvolume", music_volume);
    properties.set_bool_by_name("soundeafx", sound_eax);
    properties.set_int32_by_name("soundhrtf", static_cast<std::int32_t>(sound_hrtf));
    properties.set_int32_by_name("soundhrtf_vr", static_cast<std::int32_t>(sound_hrtf_vr));
    properties.set_int32_by_name("postermultiple", poster_multiple);
    properties.set_int32_by_name("posterquality", static_cast<std::int32_t>(poster_quality));
    properties.set_int32_by_name("cubescreenshotmaxsize", cube_screenshot_maximum_size);
    properties.set_int32_by_name("cubescreenshotfilterpasses", cube_screenshot_filter_passes);
    properties.set_bool_by_name("transpscreenshots", transparent_screenshots);
    properties.set_bool_by_name("highlodscreenshots", high_lod_screenshots);
    properties.set_bool_by_name("highlodvideoexport", high_lod_video_export);
    properties.set_bool_by_name("autocheckforupdates", auto_check_for_updates);
    properties.set_bool_by_name("autocheckforupdateshaslasttime", auto_check_for_updates_has_last_time);
    properties.set_int64_by_name("autocheckforupdateslasttime", auto_check_for_updates_last_time);
    properties.set_bool_by_name("consoleopened", console_opened);
    properties.set_bool_by_name("rideviewshakes", ride_view_shakes);
    properties.set_bool_by_name("rideviewsprings", ride_view_springs);
    properties.set_bool_by_name("rideviewlookahead", ride_view_look_ahead);
    properties.set_bool_by_name("flyviewclip", fly_view_clip);
    properties.set_bool_by_name("autoswitchnearestride", auto_switch_nearest_ride);
    properties.set_bool_by_name("lensflares", lens_flares);
    properties.set_bool_by_name("chromaticabberationeffect", chromatic_aberration_effect);
    properties.set_int32_by_name("aspectmode", static_cast<std::int32_t>(aspect_mode));
    properties.set_int32_by_name("videoexportframerate", video_export_frame_rate);
    properties.set_int32_by_name("videoexportinterlace", static_cast<std::int32_t>(video_export_interlace));
    properties.set_int32_by_name("videoexportwidth", video_export_width);
    properties.set_int32_by_name("videoexportheight", video_export_height);
    properties.set_double_by_name("videoexportaspect", video_export_aspect);
    properties.set_double_by_name("videoexportjpegqual", video_export_jpeg_quality);
    properties.set_int32_by_name("videoexportformat", static_cast<std::int32_t>(video_export_format));
    properties.set_bool_by_name("videoexportmotionblur", video_export_motion_blur);
    properties.set_int32_by_name("videoexportmotionblursamples", video_export_motion_blur_samples);
    properties.set_double_by_name("videoexportmotionblurexposure", video_export_motion_blur_exposure);
    properties.set_int32_by_name("videoexporttype", static_cast<std::int32_t>(video_export_type));
    properties.set_int32_by_name("pickingarea", picking_area);
    properties.set_int32_by_name("numundolevels", undo_levels);
    if (!screenshot_path.text.empty()) {
        properties.set_string_by_name("screenshotpath", screenshot_path.text);
    }
    if (!video_export_path.text.empty()) {
        properties.set_string_by_name("videoexportpath", video_export_path.text);
    }
    if (!development_data_path.text.empty()) {
        properties.set_string_by_name("devdatapath", development_data_path.text);
    }
    properties.set_bool_by_name("fontsmoothingenabled", font_smoothing_enabled);
    properties.set_string_by_name("graphicsapi", engine::RendererFactory::name(graphics_api));
    properties.set_bool_by_name("telemetryserverenable", telemetry_server_enable);
    properties.set_int32_by_name("telemetryserverport", telemetry_server_port);
    properties.set_int32_by_name("mousewheelmode", static_cast<std::int32_t>(mouse_wheel_mode));
    properties.set_int32_by_name("smoothscrolling", static_cast<std::int32_t>(smooth_scrolling));
    properties.set_int32_by_name("interfacescale", interface_scale);
    properties.set_int32_by_name("guitheme", static_cast<std::int32_t>(gui_theme));
    properties.set_int32_by_name("errorsandwarnings", static_cast<std::int32_t>(errors_and_warnings));
    properties.set_double_by_name("snapdistance", snap_distance);
    properties.set_double_by_name("snapangle", snap_angle);
    properties.set_double_by_name("editorflyspeed0", fly_speed);
    properties.set_double_by_name("editorflyspeed1", fast_fly_speed);
    properties.set_double_by_name("editorflyspeed2", slow_fly_speed);
    properties.set_double_by_name("fovangle", static_cast<float>(field_of_view_degrees));
    properties.set_double_by_name("formulaelementminvertexdist", formula_element_minimum_vertex_distance);
    properties.set_double_by_name("forcevectorminvertexdist", force_vector_minimum_vertex_distance);
    properties.set_double_by_name("radiuscombsize", radius_comb_size);
    properties.set_double_by_name("speedcombsize", speed_comb_size);
    properties.set_double_by_name("vertgforcecombsize", vertical_g_force_comb_size);
    properties.set_double_by_name("horzgforcecombsize", horizontal_g_force_comb_size);
    properties.set_double_by_name("timecombsize", time_comb_size);
    properties.set_double_by_name("posvertgforceredlimit", positive_vertical_g_force_red_limit);
    properties.set_double_by_name("posvertgforceyellowlimit", positive_vertical_g_force_yellow_limit);
    properties.set_double_by_name("posvertgforcegreenlimit", positive_vertical_g_force_green_limit);
    properties.set_double_by_name("negvertgforcegreenlimit", negative_vertical_g_force_green_limit);
    properties.set_double_by_name("negvertgforceyellowlimit", negative_vertical_g_force_yellow_limit);
    properties.set_double_by_name("negvertgforceredlimit", negative_vertical_g_force_red_limit);
    properties.set_double_by_name("latgforceredlimit", lateral_g_force_red_limit);
    properties.set_double_by_name("latgforceyellowlimit", lateral_g_force_yellow_limit);
    properties.set_double_by_name("latgforcegreenlimit", lateral_g_force_green_limit);
    properties.set_bool_by_name("smoothgforcecolors", smooth_g_force_colors);
    properties.set_int32_by_name("loddistance", static_cast<std::int32_t>(lod_distance));
    properties.set_int32_by_name("backgroundqual", static_cast<std::int32_t>(background_quality));
    properties.set_int32_by_name("textureresolution", static_cast<std::int32_t>(texture_resolution));
    properties.set_int32_by_name("lightshaftqual", static_cast<std::int32_t>(light_shaft_quality));
    properties.set_bool_by_name("xinputvibrationeffects", xinput_vibration_effects);
    properties.set_double_by_name("xinputvibrationeffectsstrength", xinput_vibration_effects_strength);
    properties.set_bool_by_name("mouseinverty", mouse_invert_y);
    properties.set_bool_by_name("quickexitwithescape", quick_exit_with_escape);
    properties.set_double_by_name("mousesensitivity", mouse_sensitivity);
    properties.set_double_by_name("controllersensitivity", controller_sensitivity);
    properties.set_int32_by_name("vrvignettesize", vr_vignette_size);
    properties.set_double_by_name("vrcomfort2", vr_comfort2);
    properties.set_double_by_name("vrcomfort3", vr_comfort3);
    properties.set_double_by_name("vrcomfort4", vr_comfort4);
    properties.set_int32_by_name("vrcomfort5", vr_comfort5);
    properties.set_int32_by_name("vrcomfort6", vr_comfort6);
    properties.set_int32_by_name("vrcomfort7", vr_comfort7);
    properties.set_int32_by_name("vrcomfort8", vr_comfort8);
    properties.set_double_by_name("daycyclelength", day_cycle_length);
    properties.set_double_by_name("latitude", latitude);
    properties.set_double_by_name("longitude", longitude);
    properties.set_bool_by_name("daycycleusecurrenttime", day_cycle_use_current_time);
    properties.set_bool_by_name("daycycleusecurrentdate", day_cycle_use_current_date);
    properties.set_bool_by_name("daycyclecustomlocation", day_cycle_custom_location);
    properties.set_double_by_name("fvdstallspeed", fvd.stall_speed);
    properties.set_double_by_name("fvdminvertg", fvd.minimum_vertical_g_force);
    properties.set_double_by_name("fvdmaxvertg", fvd.maximum_vertical_g_force);
    properties.set_double_by_name("fvdminhorzg", fvd.minimum_horizontal_g_force);
    properties.set_double_by_name("fvdmaxhorzg", fvd.maximum_horizontal_g_force);
    properties.set_double_by_name("fvdminrellrol", fvd.minimum_relative_roll);
    properties.set_double_by_name("fvdmaxrellrol", fvd.maximum_relative_roll);
    properties.set_double_by_name("fvdminabsroll", fvd.minimum_absolute_roll);
    properties.set_double_by_name("fvdmaxabsroll", fvd.maximum_absolute_roll);
    properties.set_int32_by_name("fvdsamplingfreq", fvd.sampling_frequency);
    properties.set_int32_by_name("fvdvertsplinetype", static_cast<std::int32_t>(fvd.vertical_spline_type));
    properties.set_int32_by_name("fvdhorzsplinetype", static_cast<std::int32_t>(fvd.horizontal_spline_type));
    properties.set_int32_by_name("fvdrollsplinetype", static_cast<std::int32_t>(fvd.roll_spline_type));
    properties.set_double_by_name("fvdtransparency", fvd.transparency);
    properties.set_bool_by_name("fvdabsroll", fvd.absolute_roll);
    properties.set_bool_by_name("fvdconstantspeed", fvd.constant_speed);
    for (std::int32_t index = 0; index < static_cast<std::int32_t>(edit_views.size()); ++index) {
        auto const& view = edit_views[static_cast<std::size_t>(index)];
        auto write_flag = [&](char const* format, bool enabled) {
            engine::format_text(key, format, index);
            properties.set_bool(key, enabled);
        };
        engine::format_text(key, "editviewmode%d", index);
        properties.set_int32(key, static_cast<std::int32_t>(view.mode));
        engine::format_text(key, "splineviewmode%d", index);
        properties.set_int32(key, static_cast<std::int32_t>(view.spline_view_mode));
        engine::format_text(key, "editviewfovy%d", index);
        properties.set_double(key, view.field_of_view_y);
        write_flag("grid%d", view.grid);
        write_flag("snap%d", view.snap);
        write_flag("local%d", view.local);
        write_flag("drawcontrolpoly%d", view.draw.control_polygon);
        write_flag("drawwireframetrack%d", view.draw.wireframe_track);
        write_flag("drawvertices%d", view.draw.vertices);
        write_flag("drawrollpoints%d", view.draw.roll_points);
        write_flag("drawseparators%d", view.draw.separators);
        write_flag("drawadditional%d", view.draw.additional);
        write_flag("drawoverlay%d", view.draw.overlay);
        write_flag("drawterrain2%d", view.draw.terrain);
        write_flag("drawscenery%d", view.draw.scenery);
        write_flag("drawsupports%d", view.draw.supports);
        write_flag("drawsupportnodes%d", view.draw.support_nodes);
        write_flag("drawspaths%d", view.draw.spaths);
    }
    properties.set_int32_by_name("splittermode", static_cast<std::int32_t>(splitter_mode));
    for (auto const& entry : default_paths) {
        key.assign("defaultpath::");
        key.append(entry.name.data(), entry.name.size());
        properties.set_string(key, entry.path.text);
    }
    properties.set_int32_by_name("winx", window_x);
    properties.set_int32_by_name("winy", window_y);
    properties.set_int32_by_name("winw", window_width);
    properties.set_int32_by_name("winh", window_height);
    properties.set_int32_by_name("winstate", static_cast<std::int32_t>(window_state));
    if (!files_to_delete.empty()) {
        key.clear();
        engine::join_file_paths(files_to_delete.size(), files_to_delete.data(), false, key);
        properties.set_string_by_name("filestodelete", key);
    }
    save_commands(properties);
}

void Settings::save(engine::JobState& job_state) const {
    engine::Properties properties;
    write_properties(properties);
    engine::FilePath settings_path;
    settings_path.assign(application_data_path());
    settings_path.append_component("nolimits2_config.xml");
    engine::FilePath previous_path;
    settings_path.with_suffix("_previous", previous_path);
    properties.save(job_state, settings_path, &previous_path);
    log_message(engine::LogLevel::detail, "%s", "Settings saved\n");
}

Settings& Settings::assign(Settings const& source) {
    *this = source;
    return *this;
}

void Settings::remove_files_to_delete() {
    for (auto path = files_to_delete.begin(); path != files_to_delete.end(); ++path) {
        engine::System::remove_file(*path);
    }
    files_to_delete.clear();
}

}
