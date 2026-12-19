#include "nolimits/setup_dialog.hpp"

#include "engine/allege.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/scroll_view.hpp"
#include "engine/gui/slider_view.hpp"
#include "engine/gui/tab_view.hpp"
#include "engine/renderer.hpp"
#include "engine/sound_layer.hpp"
#include "engine/text_format.hpp"
#include "nolimits/key_setting_table_view.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/play_view.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace nolimits {

namespace {

constexpr std::int32_t EXTENDED_VIDEO_EXPORT_FRAME_RATE_LIMIT = 7;
constexpr std::array<engine::Sizei, 2> VIDEO_EXPORT_LIMITS = {{
    {.width = 8192, .height = 4096},
    {.width = 1280, .height = 720},
}};

}

template <typename Value>
void SetupOptionList::exchange(engine::gui::DataExchange* exchange, char const* name, Value& value) const {
    auto index = index_from_value(mapped_value(static_cast<std::uint8_t>(value)));
    exchange->integer(name, &index);
    value = static_cast<Value>(value_at(index));
}

VideoExportPreset video_export_preset(VideoExportPresetId preset_index) {
    VideoExportPreset preset;
    switch (preset_index) {
    case VideoExportPresetId::dvd_pal_25p_4_3:
        preset.assign_dvd("DVD PAL 25p 4:3", 576, VideoInterlaceMode::progressive, 1.06666672f, 2);
        return preset;
    case VideoExportPresetId::dvd_pal_50i_4_3:
        preset.assign_dvd("DVD PAL 50i 4:3", 576, VideoInterlaceMode::lower_field_first, 1.06666672f, 2);
        return preset;
    case VideoExportPresetId::dvd_pal_25p_16_9:
        preset.assign_dvd("DVD PAL 25p 16:9 (Anamorph)", 576, VideoInterlaceMode::progressive, 1.42222226f, 2);
        return preset;
    case VideoExportPresetId::dvd_pal_50i_16_9:
        preset.assign_dvd("DVD PAL 50i 16:9 (Anamorph)", 576, VideoInterlaceMode::lower_field_first, 1.42222226f, 2);
        return preset;
    case VideoExportPresetId::dvd_ntsc_30p_4_3:
        preset.assign_dvd("DVD NTSC 30p 4:3", 480, VideoInterlaceMode::progressive, 0.888888896f, 3);
        return preset;
    case VideoExportPresetId::dvd_ntsc_60i_4_3:
        preset.assign_dvd("DVD NTSC 60i 4:3", 480, VideoInterlaceMode::lower_field_first, 0.888888896f, 3);
        return preset;
    case VideoExportPresetId::dvd_ntsc_30p_16_9:
        preset.assign_dvd("DVD NTSC 30p 16:9 (Anamorph)", 480, VideoInterlaceMode::progressive, 1.18518519f, 3);
        return preset;
    case VideoExportPresetId::dvd_ntsc_60i_16_9:
        preset.assign_dvd("DVD NTSC 60i 16:9 (Anamorph)", 480, VideoInterlaceMode::lower_field_first, 1.18518519f, 3);
        return preset;
    case VideoExportPresetId::hd_720_24p:
    case VideoExportPresetId::hd_720_25p:
    case VideoExportPresetId::hd_720_30p:
        preset.assign_high_definition("HD 720", 1280, 720, false);
        preset.append_high_definition_frame_rate(preset_index);
        return preset;
    case VideoExportPresetId::hd_1080_24p:
    case VideoExportPresetId::hd_1080_25p:
    case VideoExportPresetId::hd_1080_30p:
    case VideoExportPresetId::hd_1080_50p:
    case VideoExportPresetId::hd_1080_60p:
        preset.assign_high_definition("HD 1080", 1920, 1080, true);
        preset.append_high_definition_frame_rate(preset_index);
        return preset;
    case VideoExportPresetId::wqhd_1440_24p:
    case VideoExportPresetId::wqhd_1440_25p:
    case VideoExportPresetId::wqhd_1440_30p:
        preset.assign_high_definition("WQHD 1440", 2560, 1440, true);
        preset.append_high_definition_frame_rate(preset_index);
        return preset;
    case VideoExportPresetId::uhd_2160_24p:
    case VideoExportPresetId::uhd_2160_25p:
    case VideoExportPresetId::uhd_2160_30p:
        preset.assign_high_definition("UHD 2160", 3840, 2160, true);
        preset.append_high_definition_frame_rate(preset_index);
        return preset;
    case VideoExportPresetId::equirectangular_very_low:
        preset.assign_equirectangular("360\xc2\xb0 Equirect. Very Low", 1024, 512);
        return preset;
    case VideoExportPresetId::equirectangular_low:
        preset.assign_equirectangular("360\xc2\xb0 Equirect. Low", 2048, 1024);
        return preset;
    case VideoExportPresetId::equirectangular_normal:
        preset.assign_equirectangular("360\xc2\xb0 Equirect. Normal", 3840, 2160);
        return preset;
    case VideoExportPresetId::equirectangular_high:
        preset.assign_equirectangular("360\xc2\xb0 Equirect. High", 4096, 2048);
        return preset;
    case VideoExportPresetId::equirectangular_ultra:
        preset.assign_equirectangular("360\xc2\xb0 Equirect. Ultra", 8192, 4096);
        return preset;
    default:
        preset.name.assign("Custom");
        preset.assign_size(320, 240);
        preset.interlace = VideoInterlaceMode::progressive;
        preset.aspect = 1.0f;
        preset.frame_rate = 0;
        return preset;
    }
}

void exchange_vr_comfort_settings(engine::gui::DataExchange* exchange, Settings* settings) {
    exchange->byte("vr_vignette.slider", &settings->vr_vignette_size);
    exchange->float_value("vr_vignette_sensitivity.slider", &settings->vr_comfort2);
    exchange->float_value("vr_walkfly_easing.slider", &settings->vr_comfort3);
    exchange->float_value("vr_walkfly_speed.slider", &settings->vr_comfort4);
    std::uint8_t fly_by_view = settings->vr_comfort5 ? 1 : 0;
    exchange->byte("vr_flybyview.slider", &fly_by_view);
    settings->vr_comfort5 = fly_by_view != 0;
    std::uint8_t pursuit_view = settings->vr_comfort6 ? 1 : 0;
    exchange->byte("vr_pursuitview.slider", &pursuit_view);
    settings->vr_comfort6 = pursuit_view != 0;
    std::int32_t rotation = settings->vr_comfort7;
    exchange->integer("vr_rotation.slider", &rotation);
    settings->vr_comfort7 = static_cast<std::uint8_t>(rotation);
    std::int32_t teleportation = settings->vr_comfort8;
    exchange->integer("vr_teleportation.slider", &teleportation);
    settings->vr_comfort8 = static_cast<std::uint8_t>(teleportation);
    exchange->check_box("vr_perf_hud.checkbox", &settings->vr_performance_hud);
}

void SetupDialog::read_aspect_ratio() {
    if (head_mounted_mode() != 0) {
        return;
    }
    auto const combo_box = find_combo_box_view("aspectratio.combobox");
    if (combo_box.get() == nullptr) {
        return;
    }
    if (static_cast<std::uint32_t>(combo_box->selected_index) <= 4) {
        settings.aspect_mode = static_cast<AspectRatio>(combo_box->selected_index);
    }
}

void SetupDialog::read_video_export_interlacing() {
    auto const combo_box = find_combo_box_view("aviexportinterlacing.combobox");
    if (combo_box.get() == nullptr) {
        return;
    }
    if (static_cast<std::uint32_t>(combo_box->selected_index) <= 2) {
        settings.video_export_interlace = static_cast<VideoInterlaceMode>(combo_box->selected_index);
    }
}

void SetupDialog::read_video_export_frame_rate() {
    auto const combo_box = find_combo_box_view("aviexportframerate.combobox");
    if (combo_box.get() == nullptr) {
        return;
    }
    auto const selected = combo_box->selected_index;
    if (selected == -1) {
        return;
    }
    auto const& frame_rates = video_export_frame_rate_options;
    auto const limit = frame_rates.index_from_value(frame_rates.mapped_value(EXTENDED_VIDEO_EXPORT_FRAME_RATE_LIMIT));
    auto const index = selected > limit || selected < 0 ? limit : selected;
    settings.video_export_frame_rate = frame_rates.value_at(index);
}

namespace {

using engine::gui::DataExchange;
using engine::gui::DataExchangeDirection;

template <typename Value>
void exchange_byte_as_integer(DataExchange* exchange, char const* name, Value& value) {
    auto number = static_cast<std::int32_t>(value);
    exchange->integer(name, &number);
    value = static_cast<Value>(number);
}

void read_export_folder(DataExchange* exchange, char const* name, engine::FilePath& folder, engine::FilePath& path) {
    exchange->path(name, &folder);
    if (folder.text == default_browser_directory().text) {
        path.clear();
        return;
    }
    path.assign(folder);
}

void write_export_folder(DataExchange* exchange, char const* name, engine::FilePath& folder, engine::FilePath const& path) {
    folder.assign(path.text.empty() ? default_browser_directory() : path);
    exchange->path(name, &folder);
}

}

void SetupDialog::exchange_data(DataExchange* exchange) {
    auto const vr = static_cast<std::size_t>(head_mounted_mode() != 0);
    if (vr == 0) {
        exchange->integer("limitframerate.textfield", &settings.limit_frame_rate_fps);
        exchange->check_box("limitframerate.checkbox", &settings.limit_frame_rate);
        exchange->check_box("setup.vertsync.checkbox", &settings.vertical_sync);
        if (exchange->direction == DataExchangeDirection::from_controls) {
            auto const limited = settings.limit_frame_rate_fps < 1000 ? settings.limit_frame_rate_fps : 1000;
            settings.limit_frame_rate_fps = limited > 10 ? limited : 10;
        }
    }
    exchange->check_box("ssao.checkbox", &settings.ssao + vr);
    exchange->check_box("bloom.checkbox", &settings.bloom_effect + vr);
    exchange->float_value("daycyclelength.textfield", &settings.day_cycle_length);
    exchange->validate_number_minimum_effect("daycyclelength.textfield", 1.0);
    exchange->float_value("latitude.textfield", &settings.latitude);
    exchange->validate_number_range_effect("latitude.textfield", -90.0, 90.0);
    exchange->float_value("longitude.textfield", &settings.longitude);
    exchange->validate_number_range_effect("longitude.textfield", -360.0, 360.0);
    exchange->check_box("usecurrenttime.checkbox", &settings.day_cycle_use_current_time);
    exchange->check_box("usecurrentdate.checkbox", &settings.day_cycle_use_current_date);
    exchange->check_box("usecustomlocation.checkbox", &settings.day_cycle_custom_location);
    exchange->check_box("setup.soundeafx.checkbox", &settings.sound_eax);
    exchange->check_box("autocheckforupdates.checkbox", &settings.auto_check_for_updates);
    exchange->check_box("aviexportmotionblur.checkbox", &settings.video_export_motion_blur);
    exchange->integer("aviexportmotionblursamples.textfield", &settings.video_export_motion_blur_samples);
    exchange->float_value("aviexportmotionblurexposure.slider", &settings.video_export_motion_blur_exposure);
    exchange->byte("setup.texturefilter.quality.slider", &settings.texture_filter);
    exchange_byte_as_integer(exchange, "shadows.slider", settings.shadow_quality);
    exchange->check_box("vibrationeffects.checkbox", &settings.xinput_vibration_effects);
    exchange->float_value("vibrationstrength.slider", &settings.xinput_vibration_effects_strength);
    exchange->check_box("mouseinverty.checkbox", &settings.mouse_invert_y);
    exchange->check_box("quickexitwithescape.checkbox", &settings.quick_exit_with_escape);
    exchange->float_value("mousesensitivity.slider", &settings.mouse_sensitivity);
    exchange->float_value("controllersensitivity.slider", &settings.controller_sensitivity);
    exchange->integer("aviexportwidth.textfield", &settings.video_export_width);
    exchange->integer("aviexportheight.textfield", &settings.video_export_height);
    auto const& maximum = VIDEO_EXPORT_LIMITS[0];
    exchange->validate_integer_range_effect("aviexportwidth.textfield", 1, maximum.width, false);
    exchange->validate_integer_range_effect("aviexportheight.textfield", 1, maximum.height, false);
    exchange->float_value("aviexportaspectratio.textfield", &settings.video_export_aspect);
    exchange->validate_number_range_effect("aviexportaspectratio.textfield", 0.25, 4.0);
    exchange->float_value("videoexportjpegqual.slider", &settings.video_export_jpeg_quality);
    exchange->byte("postermultiple.textfield", &settings.poster_multiple);
    exchange->validate_integer_range_effect("postermultiple.textfield", 1, 8, false);
    auto poster_quality = static_cast<std::uint8_t>(settings.poster_quality);
    exchange->byte("posterquality.textfield", &poster_quality);
    settings.poster_quality = static_cast<PosterQuality>(poster_quality);
    exchange->validate_integer_range_effect("posterquality.textfield", 0, 3, false);
    exchange->short_value("cubescreenshotmaxsize.textfield", &settings.cube_screenshot_maximum_size);
    exchange->validate_integer_range_effect("cubescreenshotmaxsize.textfield", 1, 0x800, false);
    exchange->short_value("cubescreenshotfilterpasses.textfield", &settings.cube_screenshot_filter_passes);
    exchange->validate_integer_range_effect("cubescreenshotfilterpasses.textfield", 0, 1000, false);
    exchange_byte_as_integer(exchange, "levelofdetail.slider", settings.lod_distance);
    exchange_byte_as_integer(exchange, "textureresolution.slider", settings.texture_resolution);
    exchange_byte_as_integer(exchange, "backgroundquality.slider", settings.background_quality);
    exchange_byte_as_integer(exchange, "lightshaftquality.slider", settings.light_shaft_quality);
    exchange->check_box("transbgscreenshot.checkbox", &settings.transparent_screenshots);
    exchange->check_box("highlodscreenshot.checkbox", &settings.high_lod_screenshots);
    exchange->check_box("highlodvideoexport.checkbox", &settings.high_lod_video_export);
    if (telemetry_server_set_by_command_line()) {
        auto enabled = telemetry_server_enabled_by_command_line();
        exchange->check_box("telemetryserver.checkbox", &enabled);
        std::int32_t port = telemetry_server_port_by_command_line();
        exchange->integer("telemetryserverport.textfield", &port);
    } else {
        exchange->check_box("telemetryserver.checkbox", &settings.telemetry_server_enable);
        exchange->short_value("telemetryserverport.textfield", &settings.telemetry_server_port);
        exchange->validate_integer_range_effect("telemetryserverport.textfield", 0x400, 0xffff, false);
    }
    exchange_vr_comfort_settings(exchange, &settings);
    hrtf_options.exchange(exchange, "setup.hrtf.radiogroup", (&settings.sound_hrtf)[vr]);
    gui_theme_options.exchange(exchange, "setup.guitheme.combobox", settings.gui_theme);
    smooth_scrolling_options.exchange(exchange, "smoothscrolling.combobox", settings.smooth_scrolling);
    graphics_api_options.exchange(exchange, "setup.graphicsapi.combobox", settings.graphics_api);
    errors_and_warnings_options.exchange(exchange, "setup.errorsandwarnings.radiogroup", settings.errors_and_warnings);
    exchange_byte_as_integer(exchange, "setup.units.radiogroup", settings.imperial_units);
    if (exchange->direction == DataExchangeDirection::from_controls) {
        engine::FilePath folder;
        read_export_folder(exchange, "pictureexportoutputfolder.textfield", folder, settings.screenshot_path);
        read_export_folder(exchange, "videoexportoutputfolder.textfield", folder, settings.video_export_path);
        std::int32_t video_type = 0;
        exchange->integer("videotype.combobox", &video_type);
        settings.video_export_type = static_cast<VideoExportType>(video_type);
    } else if (exchange->direction == DataExchangeDirection::to_controls) {
        engine::FilePath folder;
        auto selection = static_cast<std::int32_t>(settings.video_export_interlace);
        exchange->integer("aviexportinterlacing.combobox", &selection);
        auto const& frame_rates = video_export_frame_rate_options;
        selection = frame_rates.index_from_value(frame_rates.mapped_value(settings.video_export_frame_rate));
        exchange->integer("aviexportframerate.combobox", &selection);
        selection = static_cast<std::int32_t>(settings.video_export_type);
        exchange->integer("videotype.combobox", &selection);
        write_export_folder(exchange, "pictureexportoutputfolder.textfield", folder, settings.screenshot_path);
        write_export_folder(exchange, "videoexportoutputfolder.textfield", folder, settings.video_export_path);
    }
    exchange->path("extradevdatafolder.textfield", &settings.development_data_path);
}

void SetupDialog::select_resolution(std::int32_t index) {
    if (head_mounted_mode() != 0) {
        return;
    }
    switch (settings.display_mode) {
    case WindowDisplayMode::window:
        return;
    case WindowDisplayMode::borderless_fullscreen:
        if (index < 0 || static_cast<std::int32_t>(window_sizes.size()) <= index) {
            return;
        }
        window_size_index = index;
        settings.width = window_sizes[static_cast<std::uint32_t>(index)].width;
        settings.height = window_sizes[static_cast<std::uint32_t>(index)].height;
        return;
    case WindowDisplayMode::exclusive_fullscreen: {
        if (index < 0 || static_cast<std::int32_t>(fullscreen_modes.size()) <= index) {
            return;
        }
        fullscreen_mode_index = index;
        auto const mode_index = fullscreen_modes[static_cast<std::uint32_t>(index)];
        auto const& modes = engine::display_modes();
        ASSERT_VECTOR_INDEX(mode_index, modes.size());
        auto const& mode = modes[mode_index];
        settings.width = static_cast<std::int32_t>(mode.width);
        settings.height = static_cast<std::int32_t>(mode.height);
        settings.bits_per_pixel = static_cast<std::int32_t>(mode.bits_per_pixel);
        settings.refresh_rate = display_mode_refresh_rate(mode);
        return;
    }
    default:
        return;
    }
}

namespace {
using engine::gui::ComboBoxView;

using engine::gui::Window;

constexpr std::int32_t video_export_format_choices = 5;

constexpr float FULL_SCALE_VOLUME = 65535.0f;

constexpr std::array<char const*, 5> VIDEO_EXPORT_FORMAT_NAMES = {"AVI Raw", "MOV Raw", "MOV PNG", "MOV YUV 4:2:2", "AVI JPEG"};

constexpr std::array<char const*, 4> LEVEL_OF_DETAIL_NAMES = {"Very Near", "Near", "Normal", "Far"};

constexpr std::array<char const*, 3> TEXTURE_RESOLUTION_NAMES = {"Very Low", "Low", "Medium"};

char const* quality_name(std::uint8_t value) {
    if (value == 0) {
        return "Low";
    }
    return value == 1 ? "Medium" : "High";
}

void select_option(ComboBoxView* combo, SetupOptionList const& list, std::uint8_t value) {
    combo->select_item(list.index_from_value(list.mapped_value(value)), true);
}
}

bool SetupDialog::antialiasing_description(AntialiasingMode level, std::string* name, std::string* description) {
    switch (level) {
    case AntialiasingMode::off:
        name->assign("Off");
        description->clear();
        return true;
    case AntialiasingMode::smaa_1x:
        name->assign("SMAA 1X");
        description->assign("Postprocessing (Low Performance Impact)");
        return true;
    case AntialiasingMode::msaa_2x:
        name->assign("MSAA 2X");
        description->assign("Multisampling (Medium Performance Impact)");
        return true;
    case AntialiasingMode::msaa_4x:
        name->assign("MSAA 4X");
        description->assign("Multisampling (High Performance Impact)");
        return true;
    case AntialiasingMode::msaa_8x:
        name->assign("MSAA 8X");
        description->assign("Multisampling (Very High Performance Impact)");
        return true;
    case AntialiasingMode::smaa_temporal_2x:
        name->assign("SMAA T2X");
        description->assign("Temporal Postproc. (Medium Performance Impact)");
        return true;
    case AntialiasingMode::taa_and_smaa:
        name->assign("TAA and SMAA");
        description->assign("Temporal Postproc. (Medium Performance Impact)");
        return true;
    default:
        return false;
    }
}

void SetupDialog::refresh_controls() {
    auto const previously_enabled = events_enabled;
    events_enabled = false;
    std::string size_text;
    std::string depth_text;
    auto const vr = head_mounted_mode() != 0;
    auto& window = *this;
    auto resolution = window.find_combo_box_view("setup.resolution.combobox");
    if (resolution.get() != nullptr) {
        auto* const combo = resolution.get();
        combo->clear_items(false);
        auto selection = 0;
        if (vr) {
            combo->add_item("HMD Native Resolution", true);
            combo->select_item(0, false);
            combo->set_enabled(false);
        } else if (settings.display_mode == WindowDisplayMode::exclusive_fullscreen) {
            if (fullscreen_modes.empty()) {
                combo->add_item("Not Fullscreen Modes Available", false);
            } else {
                auto const& modes = engine::display_modes();
                for (auto const mode_index : fullscreen_modes) {
                    ASSERT_VECTOR_INDEX(mode_index, modes.size());
                    auto const& mode = modes[mode_index];
                    engine::format_text(size_text, "%dx%d", static_cast<std::int32_t>(mode.width), static_cast<std::int32_t>(mode.height));
                    if (mode.bits_per_pixel != 32) {
                        engine::format_text(depth_text, " %dbpp", static_cast<std::int32_t>(mode.bits_per_pixel));
                        size_text.append(depth_text.data(), depth_text.size());
                    }
                    if (mode.refresh_rate_numerator != 0) {
                        engine::format_text(depth_text, " @ %dHz", display_mode_refresh_rate(mode));
                        size_text.append(depth_text.data(), depth_text.size());
                    }
                    combo->add_item(size_text.c_str(), false);
                }
                selection = fullscreen_mode_index;
            }
            combo->select_item(selection, false);
        } else if (settings.display_mode == WindowDisplayMode::borderless_fullscreen) {
            if (window_sizes.empty()) {
                combo->add_item("Not Sizes Available", false);
            } else {
                for (auto const& size : window_sizes) {
                    engine::format_text(size_text, "%dx%d", size.width, size.height);
                    combo->add_item(size_text.c_str(), false);
                }
                selection = window_size_index;
            }
            combo->select_item(selection, false);
        } else {
            combo->add_item("From Window", false);
            combo->select_item(0, false);
        }
        combo->refresh_items();
    }
    if (vr) {
        window.set_view_visible("setup.resolution.combobox", true);
        window.set_view_visible("setup.resolution.label", true);
        window.set_view_enabled("setup.vertsync.checkbox", false);
        window.set_view_boolean("limitframerate.checkbox", false);
        window.set_view_enabled("limitframerate.checkbox", false);
        window.set_view_enabled("limitframerate.spinbutton", false);
        window.set_view_enabled("limitframerate.textfield", false);
        window.set_view_enabled("setup.displaymode.combobox", false);
        window.set_view_enabled("setup.resolution.combobox", false);
    } else {
        auto const mode = settings.display_mode;
        auto const display_mode_index =
            !borderless_instead_of_windowed() && mode == WindowDisplayMode::exclusive_fullscreen ? 2 : (mode == WindowDisplayMode::borderless_fullscreen ? 1 : 0);
        window.set_view_integer("setup.displaymode.combobox", display_mode_index);
        window.set_view_enabled("setup.displaymode.combobox", true);
        window.set_view_boolean("setup.vertsync.checkbox", settings.vertical_sync);
        window.set_view_boolean("limitframerate.checkbox", settings.limit_frame_rate);
        window.set_view_enabled("limitframerate.checkbox", !settings.vertical_sync);
        window.set_view_enabled("limitframerate.textfield", settings.limit_frame_rate);
        window.set_view_enabled("limitframerate.spinbutton", settings.limit_frame_rate);
        bool resolution_available = false;
        switch (settings.display_mode) {
        case WindowDisplayMode::borderless_fullscreen:
            resolution_available = window_sizes.begin() != window_sizes.end();
            break;
        case WindowDisplayMode::exclusive_fullscreen:
            resolution_available = fullscreen_modes.begin() != fullscreen_modes.end();
            break;
        default:
            break;
        }
        window.set_view_enabled("setup.resolution.combobox", resolution_available);
        window.set_view_visible("setup.resolution.combobox", settings.display_mode == WindowDisplayMode::exclusive_fullscreen);
        window.set_view_visible("setup.resolution.label", settings.display_mode == WindowDisplayMode::exclusive_fullscreen);
        window.set_view_visible("setup.renderscale.combobox", settings.display_mode != WindowDisplayMode::exclusive_fullscreen);
        window.set_view_visible("setup.renderscale.label", settings.display_mode != WindowDisplayMode::exclusive_fullscreen);
    }
    auto antialiasing = window.find_combo_box_view("setup.fsaa.combobox");
    std::string antialiasing_hint;
    if (antialiasing.get() != nullptr) {
        auto* const combo = antialiasing.get();
        std::string name;
        std::string description;
        combo->clear_items(false);
        std::int32_t selected = -1;
        std::int32_t index = 0;
        for (auto const level : antialiasing_levels) {
            antialiasing_description(level, &name, &description);
            combo->add_item(name.c_str(), false);
            if (settings.fsaa == level) {
                antialiasing_hint = description;
                selected = index;
            }
            ++index;
        }
        combo->select_item(selected, false);
        combo->refresh_items();
        window.set_view_text_string("antialiasinghint.label", &antialiasing_hint);
    }
    auto texture_filter_label = window.find_view("setup.texturefilter.quality.label");
    if (texture_filter_label.get() != nullptr) {
        if (settings.texture_filter >= 2) {
            engine::format_text(size_text, "Anisotropic %d Samples", static_cast<std::int32_t>(settings.texture_filter));
            texture_filter_label->set_text(size_text.c_str());
        } else {
            texture_filter_label->set_text(settings.texture_filter == 1 ? "Trilinear" : "Bilinear");
        }
    }
    auto shadows_label = window.find_view("shadowsquality.label");
    if (shadows_label.get() != nullptr) {
        if (settings.shadow_quality != 0) {
            engine::format_text(size_text, "%d", static_cast<std::int32_t>(settings.shadow_quality));
            shadows_label->set_text(size_text.c_str());
        } else {
            shadows_label->set_text("Off");
        }
    }
    auto sound_volume = window.find_slider_view("setup.soundvolume.slider");
    if (sound_volume.get() != nullptr) {
        sound_volume->set_numeric_value(static_cast<double>(static_cast<float>(settings.sound_volume) / FULL_SCALE_VOLUME));
    }
    auto music_volume = window.find_slider_view("setup.musicvolume.slider");
    if (music_volume.get() != nullptr) {
        music_volume->set_numeric_value(static_cast<double>(static_cast<float>(settings.music_volume) / FULL_SCALE_VOLUME));
    }
    auto device = window.find_combo_box_view("setup.sounddevice.combobox");
    if (device.get() != nullptr) {
        auto* const combo = device.get();
        combo->clear_items(false);
        std::vector<std::string> devices;
        list_sound_devices(&devices);
        combo->set_enabled(!sound_device_overridden);
        ASSERT(!devices.empty());
        std::int32_t found = -1;
        std::int32_t default_index = -1;
        std::int32_t index = 0;
        for (auto const& name : devices) {
            if (name == DEFAULT_SOUND_DEVICE) {
                combo->add_item((name + " (Default)").c_str(), false);
                default_index = index;
            } else {
                combo->add_item(name.c_str(), false);
            }
            if (name == settings.openal_device) {
                combo->select_item(index, false);
                found = index;
            }
            ++index;
        }
        if (found == -1) {
            auto const fallback = default_index == -1 ? 0 : default_index;
            combo->select_item(fallback, false);
            settings.openal_device = devices[static_cast<std::size_t>(fallback)];
        }
        combo->refresh_items();
    }
    auto render_scale = window.find_combo_box_view("setup.renderscale.combobox");
    if (render_scale.get() != nullptr) {
        auto* const combo = render_scale.get();
        combo->clear_items(false);
        std::int32_t selected = 0;
        for (std::size_t index = 0; index < RENDER_SCALE_CHOICES.size(); ++index) {
            combo->add_item(RENDER_SCALE_CHOICES[index].name, false);
            if (RENDER_SCALE_CHOICES[index].percent == settings.render_scale) {
                selected = static_cast<std::int32_t>(index);
            }
        }
        combo->set_enabled(!vr);
        combo->select_item(vr ? 0 : selected, true);
    }
    auto aspect = window.find_combo_box_view("aspectratio.combobox");
    if (aspect.get() != nullptr) {
        auto* const combo = aspect.get();
        combo->clear_items(false);
        combo->add_item("Auto", false);
        combo->add_item("4:3", false);
        combo->add_item("5:4", false);
        combo->add_item("16:9", false);
        combo->add_item("16:10", false);
        combo->set_enabled(!vr);
        combo->select_item(vr ? 0 : static_cast<std::int32_t>(settings.aspect_mode), true);
    }
    auto format = window.find_combo_box_view("aviexportformat.combobox");
    if (format.get() != nullptr) {
        auto* const combo = format.get();
        combo->clear_items(false);
        for (auto const entry : video_export_format_order) {
            if (static_cast<std::uint32_t>(entry) < static_cast<std::uint32_t>(video_export_format_choices)) {
                combo->add_item(VIDEO_EXPORT_FORMAT_NAMES[static_cast<std::size_t>(entry)], false);
            }
        }
        std::int32_t selected = -1;
        for (std::int32_t index = 0; index < video_export_format_choices; ++index) {
            if (video_export_format_order[static_cast<std::size_t>(index)] == settings.video_export_format) {
                selected = index;
                break;
            }
        }
        combo->select_item(selected, true);
    }
    auto scaling = window.find_combo_box_view("setup.guiscaling.combobox");
    if (scaling.get() != nullptr) {
        auto* const combo = scaling.get();
        if (vr) {
            combo->set_enabled(false);
            select_option(combo, gui_scale_options, 0);
        } else {
            combo->set_enabled(true);
            select_option(combo, gui_scale_options, settings.interface_scale);
        }
    }
    auto checked = false;
    if (window.get_view_boolean("usecustomlocation.checkbox", &checked)) {
        window.set_view_enabled("latitude.textfield", checked);
        window.set_view_enabled("longitude.textfield", checked);
    }
    if (window.get_view_boolean("usecurrenttime.checkbox", &checked)) {
        window.set_view_enabled("daycyclelength.textfield", !checked);
    }
    std::int32_t slider_value = 0;
    if (window.get_view_integer("levelofdetail.slider", &slider_value)) {
        auto const byte = static_cast<std::uint8_t>(slider_value);
        window.set_view_text("levelofdetail.label",
                             byte <= 3 ? LEVEL_OF_DETAIL_NAMES[static_cast<std::size_t>(static_cast<std::int8_t>(slider_value))] : "Very Far");
    }
    if (window.get_view_integer("textureresolution.slider", &slider_value)) {
        auto const byte = static_cast<std::uint8_t>(slider_value);
        window.set_view_text("textureresolution.label",
                             byte <= 2 ? TEXTURE_RESOLUTION_NAMES[static_cast<std::size_t>(static_cast<std::int8_t>(slider_value))] : "High");
    }
    if (window.get_view_integer("backgroundquality.slider", &slider_value)) {
        window.set_view_text("backgroundquality.label", quality_name(static_cast<std::uint8_t>(slider_value)));
    }
    if (window.get_view_integer("lightshaftquality.slider", &slider_value)) {
        window.set_view_text("lightshaftquality.label", quality_name(static_cast<std::uint8_t>(slider_value)));
    }
    if (window.get_view_boolean("xinputdevice.checkbox", &checked)) {
        window.set_view_enabled("vibrationeffects.checkbox", checked);
        if (!checked) {
            window.set_view_boolean("vibrationeffects.checkbox", false);
        }
    }
    if (window.get_view_boolean("vibrationeffects.checkbox", &checked)) {
        window.set_view_enabled("vibrationstrength.slider", checked);
    }
    auto const motion_blur = settings.video_export_motion_blur;
    window.set_view_enabled("aviexportmotionblursamples.textfield", motion_blur);
    window.set_view_enabled("aviexportmotionblursamples.spinbutton", motion_blur);
    window.set_view_enabled("aviexportmotionblurexposure.slider", motion_blur);
    events_enabled = previously_enabled;
}

namespace {
using engine::gui::GUIObject;

using engine::gui::ObjectEventData;

constexpr std::array<char const*, 3> FOLDER_NAMES = {"Video Export Output", "Picture Export Output", "Extra Dev Data"};

constexpr std::array<char const*, 3> FOLDER_FIELDS = {"videoexportoutputfolder.textfield", "pictureexportoutputfolder.textfield",
                                                      "extradevdatafolder.textfield"};

std::int32_t rounded_percent(float quality) {
    auto const limited = std::fmin(quality, 1.0f) * 100.0f;
    auto const scaled = quality > 0.0f ? limited : 0.0f;
    return static_cast<std::int32_t>(scaled + (!(scaled >= 0.0f) ? -0.49999988f : 0.5f));
}

std::uint8_t clamped_to(std::int32_t value, std::int32_t maximum) {
    auto const limited = value < maximum ? value : maximum;
    return static_cast<std::uint8_t>(limited > 0 ? limited : 0);
}

std::uint16_t volume_argument(ObjectEventData const* data) {
    auto const scaled = static_cast<float>(engine::gui::object_event_number(data)) * 65535.0f;
    return static_cast<std::uint16_t>(static_cast<std::int32_t>(scaled));
}
}

void SetupDialog::update_video_export_controls() {
    auto& window = *this;
    auto const video_type = settings.video_export_type;
    auto not_equirectangular = video_type != VideoExportType::equirectangular_360;
    auto const export_format = settings.video_export_format;
    std::int32_t preset = 0;
    auto const custom_preset = window.get_view_integer("aviexportpreset.combobox", &preset) && preset < 1;
    if (custom_preset) {
        preset = 0;
    }
    auto const aspect_editable = custom_preset && not_equirectangular;
    window.set_view_enabled("aviexportwidth.textfield", custom_preset);
    window.set_view_enabled("aviexportheight.textfield", custom_preset);
    window.set_view_enabled("aviexportframerate.combobox", custom_preset);
    window.set_view_enabled("aviexportaspectratio.textfield", aspect_editable);
    window.set_view_enabled("aviexportinterlacing.combobox", aspect_editable);
    window.set_view_enabled("videotype.combobox", custom_preset);
    bool motion_blur_enabled = true;
    if (preset == video_export_preset_index) {
        if (video_type == VideoExportType::equirectangular_360) {
            window.set_view_numeric("aviexportaspectratio.textfield", 1.0);
            window.set_view_integer("aviexportinterlacing.combobox", 0);
            window.set_view_boolean("aviexportmotionblur.checkbox", false);
            motion_blur_enabled = false;
        }
    } else {
        video_export_preset_index = preset;
        auto const values = video_export_preset(static_cast<VideoExportPresetId>(preset));
        window.set_view_integer("aviexportwidth.textfield", values.width);
        window.set_view_integer("aviexportheight.textfield", values.height);
        window.set_view_integer("aviexportinterlacing.combobox", static_cast<std::int32_t>(values.interlace));
        window.set_view_integer("aviexportframerate.combobox",
                                video_export_frame_rate_options.index_from_value(video_export_frame_rate_options.mapped_value(values.frame_rate)));
        window.set_view_numeric("aviexportaspectratio.textfield", static_cast<double>(values.aspect));
        window.set_view_integer("videotype.combobox", static_cast<std::int32_t>(values.video_type));
        if (values.video_type == VideoExportType::equirectangular_360) {
            window.set_view_boolean("aviexportmotionblur.checkbox", false);
            motion_blur_enabled = false;
        }
    }
    window.set_view_enabled("aviexportmotionblur.checkbox", motion_blur_enabled);
    auto const jpeg = export_format == VideoExportFormat::avi_jpeg;
    window.set_view_visible("videoexportjpegqual.slider", jpeg);
    window.set_view_visible("videoexportjpegqual.label1", jpeg);
    window.set_view_visible("videoexportjpegqual.label2", jpeg);
    if (export_format != VideoExportFormat::avi_jpeg) {
        return;
    }
    float quality = 0.0f;
    window.get_view_float("videoexportjpegqual.slider", &quality);
    std::array<char, 0x100> text{};
    std::snprintf(text.data(), text.size(), "%d%%", rounded_percent(quality));
    window.set_view_text("videoexportjpegqual.label2", text.data());
}

void SetupDialog::update_hrtf_controls(bool enabled) {
    if (!enabled) {
        return;
    }
    auto& window = *this;
    auto hrtf_enabled = false;
    std::string status;
    auto* const layer = engine::SoundLayer::instance();
    if (layer != nullptr) {
        if (!layer->hrtf_status(hrtf_enabled, status)) {
            status.clear();
        }
    }
    auto* const display = engine::head_mounted_display();
    std::int32_t index = 0;
    window.get_view_integer("setup.hrtf.radiogroup", &index);
    SetupOption const* selected = nullptr;
    if (index >= 0 && static_cast<std::size_t>(index) < hrtf_options.options.size()) {
        selected = &hrtf_options.options[static_cast<std::size_t>(index)];
    } else {
        for (auto const& option : hrtf_options.options) {
            if (option.is_default) {
                selected = &option;
                break;
            }
        }
    }
    if (selected != nullptr) {
        auto const mode = static_cast<engine::HrtfMode>(selected->value);
        if (hrtf_enabled && mode == engine::HrtfMode::on) {
            status.assign("Enabled");
        } else if (!hrtf_enabled && mode == engine::HrtfMode::off) {
            status.assign("Disabled");
        }
    }
    window.set_view_string("setup.hrtfstatus.textfield", status.c_str());
    window.set_view_text("setup.hrtfauto.radiobutton", display == nullptr ? "Automatic (Default)" : "Automatic");
    window.set_view_text("setup.hrtfon.radiobutton", display == nullptr ? "On" : "On (Default)");
}

bool SetupDialog::confirm_close(engine::gui::DialogResult reason) {
    auto const result = Dialog::confirm_close(reason);
    if (settings.openal_device == DEFAULT_SOUND_DEVICE) {
        settings.openal_device.clear();
    }
    return result;
}

bool SetupDialog::handle_pressed(GUIObject* source) {
    if (!events_enabled) {
        return false;
    }
    if (source->has_identifier("usecurrenttime.checkbox") || source->has_identifier("usecustomlocation.checkbox")) {
        refresh_controls();
        return true;
    }
    if (source->has_identifier("videoexportoutputfolder.button")) {
        choose_folder(SetupFolderKind::video_export_output);
        return true;
    }
    if (source->has_identifier("pictureexportoutputfolder.button")) {
        choose_folder(SetupFolderKind::picture_export_output);
        return true;
    }
    if (source->has_identifier("extradevdatafolder.button")) {
        choose_folder(SetupFolderKind::extra_dev_data);
        return true;
    }
    if (source->has_identifier("xinputdevice.checkbox") || source->has_identifier("vibrationeffects.checkbox")) {
        refresh_controls();
        return true;
    }
    return source->has_identifier("ssao.checkbox") || source->has_identifier("bloom.checkbox");
}

void SetupDialog::choose_folder(SetupFolderKind kind) {
    if (kind < SetupFolderKind::video_export_output || kind > SetupFolderKind::extra_dev_data) {
        return;
    }
    auto& window = *this;
    engine::FilePath current;
    engine::FilePath chosen;
    std::string title = "Select ";
    title.append(FOLDER_NAMES[static_cast<std::size_t>(kind)]);
    title.append(" Folder");
    std::string text;
    auto const* const field = FOLDER_FIELDS[static_cast<std::size_t>(kind)];
    window.get_view_string(field, &text);
    current.set_text(text.c_str());
    if (choose_folder_dialog(title.c_str(), nullptr, &current, &chosen)) {
        chosen.get_text(text);
        window.set_view_string(field, text.c_str());
    }
}

void SetupDialog::help_requested() {
    if (!events_enabled) {
        return;
    }
    std::string page = "pages/setup.html";
    std::string anchor;
    auto tab = find_tab_view("tab");
    if (tab.get() != nullptr) {
        auto const selected = tab->integer_value();
        if (selected >= 0 && selected < static_cast<std::int32_t>(tab->child_views.size())) {
            auto const child = tab->child_view_at(selected);
            if (child.get() != nullptr) {
                auto const& identifier = child->identifier;
                if (identifier == "audio.tab") {
                    anchor = "#audiotab";
                } else if (identifier == "controls.tab") {
                    anchor = "#controlstab";
                } else if (identifier == "display.tab") {
                    anchor = "#displaytab";
                } else if (identifier == "detail.tab") {
                    anchor = "#detailtab";
                } else if (identifier == "others.tab") {
                    anchor = "#otherstab";
                } else if (identifier == "videoexport.tab") {
                    anchor = "#videoexporttab";
                } else if (identifier == "pictureexport.tab") {
                    anchor = "#pictureexporttab";
                } else if (identifier == "vr.tab") {
                    anchor = "#virtualrealitytab";
                }
            }
        }
    }
    page.append(anchor.data(), anchor.size());
    HelpBrowser::open_page(page.c_str());
}

void SetupDialog::update_jpeg_quality_label(float quality) {
    std::array<char, 0x100> text{};
    std::snprintf(text.data(), text.size(), "%d%%", rounded_percent(quality));
    set_view_text("videoexportjpegqual.label2", text.data());
}

void SetupDialog::read_sound_device() {
    if (sound_device_overridden) {
        return;
    }
    auto combo = find_combo_box_view("setup.sounddevice.combobox");
    if (combo.get() == nullptr) {
        return;
    }
    auto const selected = combo->selected_index;
    if (selected == -1) {
        return;
    }
    std::vector<std::string> devices;
    list_sound_devices(&devices);
    if (selected >= 0 && devices.size() > static_cast<std::size_t>(selected)) {
        settings.openal_device = devices[static_cast<std::size_t>(selected)];
    }
}

void SetupDialog::select_display_mode(WindowDisplayMode mode) {
    if (head_mounted_mode() != 0) {
        refresh_controls();
        return;
    }
    settings.display_mode = WindowDisplayMode::window;
    auto const resolved = !borderless_instead_of_windowed() && mode == WindowDisplayMode::exclusive_fullscreen
                              ? WindowDisplayMode::exclusive_fullscreen
                          : mode == WindowDisplayMode::borderless_fullscreen ? WindowDisplayMode::borderless_fullscreen
                                                                             : WindowDisplayMode::window;
    if (resolved == WindowDisplayMode::borderless_fullscreen) {
        auto const largest = std::ranges::max_element(window_sizes, {}, [](engine::Sizei const& size) {
            return static_cast<std::int64_t>(size.width) * size.height;
        });
        auto const index = largest == window_sizes.end() ? -1 : static_cast<std::int32_t>(largest - window_sizes.begin());
        window_size_index = index;
        if (index != -1) {
            settings.display_mode = WindowDisplayMode::borderless_fullscreen;
            auto const& size = window_sizes[static_cast<std::size_t>(index)];
            settings.width = size.width;
            settings.height = size.height;
        }
    } else if (resolved == WindowDisplayMode::exclusive_fullscreen) {
        engine::gui::Size const requested_size = {.width = settings.width, .height = settings.height};
        auto const index =
            engine::Renderer::instance()->find_display_mode(&fullscreen_modes, &requested_size, settings.bits_per_pixel, settings.refresh_rate);
        fullscreen_mode_index = static_cast<std::int32_t>(index);
        if (static_cast<std::int32_t>(index) != -1) {
            auto const mode_index = fullscreen_modes[static_cast<std::size_t>(index)];
            auto const& modes = engine::display_modes();
            ASSERT_VECTOR_INDEX(mode_index, modes.size());
            auto const display_mode = modes[mode_index];
            settings.display_mode = WindowDisplayMode::exclusive_fullscreen;
            settings.width = static_cast<std::int32_t>(display_mode.width);
            settings.height = static_cast<std::int32_t>(display_mode.height);
            settings.bits_per_pixel = static_cast<std::int32_t>(display_mode.bits_per_pixel);
            settings.refresh_rate = display_mode_refresh_rate(display_mode);
        }
    }
    refresh_controls();
}

void SetupDialog::select_antialiasing(std::int32_t index) {
    if (index == -1 || antialiasing_levels.size() <= static_cast<std::size_t>(static_cast<std::int64_t>(index))) {
        return;
    }
    auto const level = antialiasing_levels[static_cast<std::size_t>(index)];
    if (level == settings.fsaa) {
        return;
    }
    settings.fsaa = level;
    refresh_controls();
}

bool SetupDialog::handle_object_event(GUIObject* source, ObjectEventData const* data) {
    if (!events_enabled) {
        return false;
    }
    auto const type = static_cast<engine::gui::ViewEvent>(data->type);
    if (type < engine::gui::ViewEvent::boolean_value_changed || type > engine::gui::ViewEvent::key_setting_changed) {
        return false;
    }
    auto const vr = head_mounted_mode() != 0;
    switch (type) {
    case engine::gui::ViewEvent::boolean_value_changed:
        if (source->has_identifier("setup.vertsync.checkbox")) {
            if (!vr) {
                auto const value = data->argument != 0;
                settings.vertical_sync = value;
                if (data->argument != 0) {
                    settings.limit_frame_rate = false;
                }
            }
            refresh_controls();
            return true;
        }
        if (source->has_identifier("limitframerate.checkbox")) {
            if (!vr) {
                settings.limit_frame_rate = data->argument != 0;
                if (data->argument != 0) {
                    settings.vertical_sync = false;
                }
            }
            refresh_controls();
            return true;
        }
        if (source->has_identifier("aviexportmotionblur.checkbox")) {
            settings.video_export_motion_blur = data->argument != 0;
            refresh_controls();
            return true;
        }
        if (!source->has_identifier("vr_perf_hud.checkbox") || !vr) {
            return false;
        }
        if (auto* const display = engine::head_mounted_display(); display != nullptr) {
            display->set_performance_hud(data->argument != 0);
        }
        return false;
    case engine::gui::ViewEvent::integer_value_changed:
        if (source->has_identifier("setup.texturefilter.quality.slider")) {
            settings.texture_filter = clamped_to(data->argument, maximum_texture_filter());
            refresh_controls();
            return true;
        }
        if (source->has_identifier("shadows.slider")) {
            settings.shadow_quality = clamped_to(data->argument, 4);
            refresh_controls();
            return true;
        }
        if (source->has_identifier("levelofdetail.slider")) {
            settings.lod_distance = static_cast<LevelOfDetailDistance>(clamped_to(data->argument, 4));
            refresh_controls();
            return true;
        }
        if (source->has_identifier("textureresolution.slider")) {
            settings.texture_resolution = static_cast<TextureResolution>(clamped_to(data->argument, 3));
            refresh_controls();
            return true;
        }
        if (source->has_identifier("backgroundquality.slider")) {
            settings.background_quality = static_cast<BackgroundQuality>(clamped_to(data->argument, 2));
            refresh_controls();
            return true;
        }
        if (source->has_identifier("lightshaftquality.slider")) {
            settings.light_shaft_quality = static_cast<LightShaftQuality>(clamped_to(data->argument, 2));
            refresh_controls();
            return true;
        }
        return source->has_identifier("setup.hrtf.radiogroup");
    case engine::gui::ViewEvent::numeric_value_changed:
        if (source->has_identifier("setup.soundvolume.slider")) {
            settings.sound_volume = volume_argument(data);
            return true;
        }
        if (source->has_identifier("setup.musicvolume.slider")) {
            settings.music_volume = volume_argument(data);
            return true;
        }
        if (source->has_identifier("videoexportjpegqual.slider")) {
            update_jpeg_quality_label(static_cast<float>(engine::gui::object_event_number(data)));
            return true;
        }
        return false;
    case engine::gui::ViewEvent::combo_selection_changed: {
        auto const index = data->argument;
        if (source->has_identifier("setup.sounddevice.combobox")) {
            read_sound_device();
            return true;
        }
        if (source->has_identifier("setup.renderscale.combobox")) {
            if (!vr && index >= 0 && static_cast<std::size_t>(index) < RENDER_SCALE_CHOICES.size()) {
                settings.render_scale = RENDER_SCALE_CHOICES[static_cast<std::size_t>(index)].percent;
            }
            return true;
        }
        if (source->has_identifier("aspectratio.combobox")) {
            if (!vr) {
                read_aspect_ratio();
            }
            return true;
        }
        if (source->has_identifier("aviexportpreset.combobox")) {
            update_video_export_controls();
            return true;
        }
        if (source->has_identifier("aviexportinterlacing.combobox")) {
            read_video_export_interlacing();
            return true;
        }
        if (source->has_identifier("aviexportframerate.combobox")) {
            read_video_export_frame_rate();
            return true;
        }
        if (source->has_identifier("aviexportformat.combobox")) {
            auto format = VideoExportFormat::avi_raw;
            if (static_cast<std::uint32_t>(index) <= 4) {
                format = video_export_format_order[static_cast<std::size_t>(index)];
            }
            settings.video_export_format = format;
            update_video_export_controls();
            return true;
        }
        if (source->has_identifier("videotype.combobox")) {
            if (index >= 0) {
                settings.video_export_type = static_cast<VideoExportType>(index);
                update_video_export_controls();
            }
            return true;
        }
        if (source->has_identifier("setup.fontsmoothing.combobox")) {
            if (!vr) {
                settings.font_smoothing_enabled = index == 1;
            }
            return true;
        }
        if (source->has_identifier("setup.guiscaling.combobox")) {
            if (!vr) {
                settings.interface_scale = gui_scale_options.value_at(index);
            }
            return true;
        }
        if (source->has_identifier("setup.displaymode.combobox")) {
            if (!vr) {
                select_display_mode(static_cast<WindowDisplayMode>(index));
            }
            return true;
        }
        if (source->has_identifier("setup.resolution.combobox")) {
            if (!vr) {
                select_resolution(index);
            }
            return true;
        }
        if (source->has_identifier("setup.fsaa.combobox")) {
            select_antialiasing(index);
            return true;
        }
        return false;
    }
    case engine::gui::ViewEvent::key_setting_key:
    case engine::gui::ViewEvent::key_setting_button:
        return (data->argument & 0xff) != 1;
    case engine::gui::ViewEvent::key_setting_changed: {
        if (assigning_key) {
            return true;
        }
        assigning_key = true;
        auto* const table = dynamic_cast<KeySettingTableView*>(source);
        auto const finish = [&]() {
            assigning_key = false;
            return true;
        };
        auto const index = data->argument;
        if (table == nullptr || index < 0 || static_cast<std::int32_t>(table->entries.size()) <= index) {
            return finish();
        }
        auto const& entry = *table->entry(index);
        auto const command_index = entry.command_index;
        if (command_index < 0 || static_cast<std::int32_t>(settings.command_list.commands.size()) <= command_index) {
            return finish();
        }
        auto& command = settings.command_list.command(command_index);
        command.key = 0;
        command.second_key = 0;
        command.button = MouseButton::none;
        if (entry.key != 0) {
            command.key = entry.key;
            if (entry.second_key != 0 && entry.key != entry.second_key) {
                command.second_key = entry.second_key;
            }
        }
        if (entry.button != MouseButton::none) {
            command.button = entry.button;
        }
        command.input_text(table->entries[static_cast<std::size_t>(index)].input_text, false);
        auto const button_code = entry.button;
        auto const key_code = entry.key;
        auto const second_key_code = entry.second_key;
        auto const count = static_cast<std::int32_t>(settings.command_list.commands.size());
        for (std::int32_t other_index = 0; other_index < count; ++other_index) {
            if (static_cast<std::uint32_t>(command_index) == static_cast<std::uint32_t>(other_index)) {
                continue;
            }
            auto& other = settings.command_list.command(other_index);
            auto changed = false;
            auto other_button = other.button;
            if (other_button == button_code) {
                other.button = MouseButton::none;
                other_button = MouseButton::none;
                changed = true;
            }
            if (key_code != 0) {
                other.clear_collision(key_code, changed);
            }
            if (second_key_code != 0) {
                auto second_changed = false;
                other.clear_collision(second_key_code, second_changed);
                if (!second_changed && !changed) {
                    continue;
                }
            } else if (!changed) {
                continue;
            }
            table->propagate_command(index, static_cast<std::size_t>(other_index), other, other_button);
        }
        table->invalidate_area(nullptr);
        return finish();
    }
    default:
        return false;
    }
}

namespace {
constexpr std::int32_t KEY_TABLE_CLEAR_CODE = 5;
}

SetupDialog::~SetupDialog() = default;

void SetupDialog::fill_key_table() {
    auto& window = *this;
    auto scroll = window.find_scroll_view("keyassignment.scrollview");
    if (scroll.get() == nullptr) {
        return;
    }
    auto callback = scroll->event_callback_reference();
    while (scroll->child_views.size() != 0) {
        auto const last = static_cast<std::int32_t>(scroll->child_views.size()) - 1;
        auto child = scroll->child_view_at(last);
        scroll->remove_child_view(child.get());
    }
    engine::IntrusivePointer<KeySettingTableView> const table(new KeySettingTableView());
    table->set_event_callback_object(callback.get());
    table->clear_code = KEY_TABLE_CLEAR_CODE;
    table->keyboard_mode = true;
    auto const count = settings.command_list.commands.size();
    for (std::size_t index = 0; index < count; ++index) {
        ASSERT_VECTOR_INDEX(index, settings.command_list.commands.size());
        auto& command = settings.command_list.commands[index];
        KeySettingEntry entry;
        entry.name = command.name;
        command.input_text(entry.input_text, false);
        entry.assignable = ((command.flags >> 1) & 1) != 0;
        entry.key = command.key;
        entry.second_key = command.second_key;
        entry.button = command.button;
        entry.second_input_enabled = true;
        entry.enabled_flags = {1, 1, 1};
        entry.command_index = static_cast<std::int32_t>(index);
        table->add_entry(&entry);
    }
    auto child = engine::IntrusivePointer<engine::gui::View>::retained(table.get());
    scroll->add_child_view(&child);
    child.reset();
}
}
