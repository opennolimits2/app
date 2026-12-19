#include "nolimits/setup_dialog.hpp"

#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/border_view.hpp"
#include "engine/gui/check_box_view.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/slider_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_factory.hpp"
#include "engine/sound_layer.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/play_view.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <new>
#include <string>
#include <vector>

namespace nolimits {

namespace {

using engine::gui::ComboBoxView;
using engine::gui::Window;

constexpr std::array<AntialiasingMode, 7> ANTIALIASING_CANDIDATES = {
    AntialiasingMode::off,     AntialiasingMode::smaa_1x, AntialiasingMode::smaa_temporal_2x, AntialiasingMode::taa_and_smaa,
    AntialiasingMode::msaa_2x, AntialiasingMode::msaa_4x, AntialiasingMode::msaa_8x,
};
constexpr std::array<VideoExportFormat, 5> FORMAT_ORDER = {VideoExportFormat::avi_raw, VideoExportFormat::avi_jpeg, VideoExportFormat::mov_png,
                                                           VideoExportFormat::mov_raw, VideoExportFormat::mov_yuv_422};
constexpr std::int32_t MINIMUM_FRAME_RATE = 10;
constexpr std::int32_t MAXIMUM_FRAME_RATE = 1000;
constexpr std::int32_t MINIMUM_MOTION_BLUR_SAMPLES = 2;
constexpr std::int32_t MAXIMUM_MOTION_BLUR_SAMPLES = 32;
constexpr std::int32_t MINIMUM_TELEMETRY_PORT = 0x400;

}

template <typename Value>
void SetupOptionList::add_option(char const* name, Value value, bool is_default) {
    options.push_back({.name = name, .value = static_cast<std::uint8_t>(value), .is_default = is_default});
}

template <typename Value>
void SetupDialog::configure_slider(char const* identifier, std::int32_t maximum, Value& value) {
    auto slider = find_slider_view(identifier);
    if (slider.get() == nullptr) {
        return;
    }
    slider->set_range(0.0, static_cast<double>(static_cast<std::uint32_t>(maximum)));
    slider->set_integer_values(true);
    auto const number = static_cast<std::int32_t>(value);
    value = static_cast<Value>(number == 0 ? 0 : std::min<std::int32_t>(number, maximum));
}

namespace {

void fill_option_combo(ComboBoxView* combo, SetupOptionList const& list) {
    combo->clear_items(false);
    for (auto const& option : list.options) {
        combo->add_item(option.name.c_str(), false);
    }
    combo->refresh_items();
}

void shift_up(engine::gui::View& view, std::int32_t offset) {
    engine::gui::Rect const moved = {.x = view.rect.x, .y = view.rect.y + offset, .width = view.rect.width, .height = view.rect.height};
    view.set_rect(&moved);
}

}

void SetupDialog::configure_vr_comfort_controls(engine::gui::Dialog* dialog) {
    auto slider = dialog->find_slider_view("vr_vignette.slider");
    if (slider.get() == nullptr) {
        return;
    }
    slider->set_integer_values(true);
    slider->set_range(0.0, 10.0);
}

SetupDialog::SetupDialog(std::vector<std::uint64_t> const* fullscreen_mode_source, std::vector<engine::gui::Size> const* window_size_source)
    : fullscreen_modes(fullscreen_mode_source->begin(), fullscreen_mode_source->end()) {
    window_sizes.reserve(window_size_source->size());
    for (auto const& size : *window_size_source) {
        window_sizes.push_back({.width = size.width, .height = size.height});
    }
    assigning_key = false;
    events_enabled = false;
    video_export_preset_index = -1;
    fullscreen_mode_index = -1;
    window_size_index = -1;
    video_export_format_order = FORMAT_ORDER;
    hrtf_options.add_option("Auto", engine::HrtfMode::automatic, true);
    hrtf_options.add_option("On", engine::HrtfMode::on, false);
    hrtf_options.add_option("Off", engine::HrtfMode::off, false);
    gui_theme_options.add_option("Automatic", GuiTheme::automatic, true);
    gui_theme_options.add_option("Light", GuiTheme::light, false);
    gui_theme_options.add_option("Dark", GuiTheme::dark, false);
    smooth_scrolling_options.add_option("Off", SmoothScrolling::off, false);
    smooth_scrolling_options.add_option("Low", SmoothScrolling::low, false);
    smooth_scrolling_options.add_option("Medium", SmoothScrolling::medium, true);
    smooth_scrolling_options.add_option("High", SmoothScrolling::high, false);
    gui_scale_options.add_option("100%", 1, true);
    gui_scale_options.add_option("125%", 6, false);
    gui_scale_options.add_option("150%", 2, false);
    gui_scale_options.add_option("175%", 7, false);
    gui_scale_options.add_option("200%", 3, false);
    gui_scale_options.add_option("250%", 4, false);
    gui_scale_options.add_option("300%", 5, false);
    errors_and_warnings_options.add_option("All", 0, true);
    errors_and_warnings_options.add_option("NoWarn", 1, true);
    errors_and_warnings_options.add_option("Neither", 2, true);
    graphics_api_options.add_option(engine::RendererFactory::title(engine::RendererBackend::automatic), engine::RendererBackend::automatic, true);
    for (auto const backend : engine::RendererFactory::available()) {
        graphics_api_options.add_option(engine::RendererFactory::title(backend), backend, false);
    }
    video_export_frame_rate_options.add_frame_rate("15", 0, true);
    video_export_frame_rate_options.add_frame_rate("23.976", 8, false);
    video_export_frame_rate_options.add_frame_rate("24", 1, false);
    video_export_frame_rate_options.add_frame_rate("25", 2, false);
    video_export_frame_rate_options.add_frame_rate("29.97", 3, false);
    video_export_frame_rate_options.add_frame_rate("30", 4, false);
    video_export_frame_rate_options.add_frame_rate("48", 5, false);
    video_export_frame_rate_options.add_frame_rate("50", 6, false);
    video_export_frame_rate_options.add_frame_rate("59.94", 9, false);
    video_export_frame_rate_options.add_frame_rate("60", 7, false);
    antialiasing_levels.clear();
    auto* const renderer = engine::Renderer::instance();
    for (auto const level : ANTIALIASING_CANDIDATES) {
        if (renderer_supports_antialiasing(renderer, level, nullptr)) {
            antialiasing_levels.push_back(level);
        }
    }
    {
        engine::FilePath const path("base:data/gui/main/setupwindow.xml");
        load_path(path, true);
    }
    auto& window = *this;
    window.set_view_visible("vr_intern_warning.label", false);
    window.set_view_visible("vr_intern_prefsize_test.border", false);
    auto* const display = engine::head_mounted_display();
    auto hud_visible = false;
    if (display != nullptr && display->present()) {
        hud_visible = developer_mode();
    }
    window.set_view_visible("vr_copy_to_screen.checkbox", false);
    window.set_view_visible("vr_perf_hud.checkbox", hud_visible);
    window.set_view_visible("setup.soundspeakers.combobox", false);
    window.set_view_visible("setup.soundspeakers.label", false);
    auto const shift = static_cast<std::int32_t>(engine::gui::scale() * -30.0f);
    auto effects = window.find_check_box_view("setup.soundeafx.checkbox");
    if (effects.get() != nullptr) {
        shift_up((*effects.get()), shift);
    }
    auto border = window.find_border_view("setup.hrtf.border");
    if (border.get() != nullptr) {
        shift_up(*static_cast<engine::gui::View*>(border.get()), shift);
    }
    configure_vr_comfort_controls(this);
}

void SetupDialog::update_controls() {
    auto& window = *this;
    auto* const renderer = engine::Renderer::instance();
    auto const vr = head_mounted_mode();
    window.set_view_visible("autocheckforupdates.checkbox", false);
    configure_slider("setup.texturefilter.quality.slider", maximum_texture_filter(), settings.texture_filter);
    configure_slider("shadows.slider", 4, settings.shadow_quality);
    configure_slider("levelofdetail.slider", 4, settings.lod_distance);
    configure_slider("textureresolution.slider", 3, settings.texture_resolution);
    configure_slider("backgroundquality.slider", 2, settings.background_quality);
    configure_slider("lightshaftquality.slider", 2, settings.light_shaft_quality);
    if (!vr) {
        auto frame_rate = window.find_text_field_view("limitframerate.textfield");
        if (frame_rate.get() != nullptr) {
            frame_rate->set_integer_range(MINIMUM_FRAME_RATE, MAXIMUM_FRAME_RATE);
        }
    }
    auto samples = window.find_text_field_view("aviexportmotionblursamples.textfield");
    if (samples.get() != nullptr) {
        samples->set_integer_range(MINIMUM_MOTION_BLUR_SAMPLES, MAXIMUM_MOTION_BLUR_SAMPLES);
    }
    Dialog::update_controls();
    fill_key_table();
    auto smoothing = window.find_combo_box_view("setup.fontsmoothing.combobox");
    if (smoothing.get() != nullptr) {
        auto* const combo = smoothing.get();
        combo->clear_items(false);
        combo->set_enabled(!vr);
        combo->add_item("Simple", false);
        combo->add_item("LCD Mode", false);
        if (!vr) {
            combo->select_item(settings.font_smoothing_enabled, false);
        }
        combo->refresh_items();
    }
    auto scaling = window.find_combo_box_view("setup.guiscaling.combobox");
    if (scaling.get() != nullptr) {
        auto* const combo = scaling.get();
        fill_option_combo(combo, gui_scale_options);
        if (vr) {
            combo->set_enabled(false);
            combo->select_item(gui_scale_options.index_from_value(gui_scale_options.mapped_value(0)), true);
        } else {
            combo->set_enabled(true);
            combo->select_item(gui_scale_options.index_from_value(gui_scale_options.mapped_value(settings.interface_scale)), true);
        }
    }
    auto presets = window.find_combo_box_view("aviexportpreset.combobox");
    if (presets.get() != nullptr) {
        auto* const combo = presets.get();
        combo->clear_items(false);
        combo->add_item("Custom", false);
        std::int32_t matched = 0;
        for (auto index = static_cast<std::int32_t>(VideoExportPresetId::dvd_pal_25p_4_3);
             index <= static_cast<std::int32_t>(VideoExportPresetId::equirectangular_ultra); ++index) {
            auto const preset = video_export_preset(static_cast<VideoExportPresetId>(index));
            combo->add_item(preset.name.c_str(), false);
            if (settings.video_export_width != preset.width || settings.video_export_height != preset.height) {
                continue;
            }
            auto const difference = static_cast<double>(std::fabs(settings.video_export_aspect - preset.aspect));
            if (difference > 0.005 || !(difference == difference)) {
                continue;
            }
            if (settings.video_export_frame_rate != preset.frame_rate || settings.video_export_interlace != preset.interlace) {
                continue;
            }
            if (settings.video_export_type == preset.video_type) {
                matched = index;
            }
        }
        video_export_preset_index = matched;
        combo->select_item(matched, false);
        combo->refresh_items();
    }
    auto frame_rates = window.find_combo_box_view("aviexportframerate.combobox");
    if (frame_rates.get() != nullptr) {
        auto* const combo = frame_rates.get();
        combo->clear_items(false);
        for (auto const& option : video_export_frame_rate_options.options) {
            combo->add_item(option.name.c_str(), false);
        }
        combo->refresh_items();
        combo->select_item(video_export_frame_rate_options.index_from_value(video_export_frame_rate_options.mapped_value(settings.video_export_frame_rate)),
                           true);
    }
    auto interlacing = window.find_combo_box_view("aviexportinterlacing.combobox");
    if (interlacing.get() != nullptr) {
        auto* const combo = interlacing.get();
        combo->clear_items(false);
        combo->add_item("Progressive", false);
        combo->add_item("Lower Field First", false);
        combo->add_item("Upper Field First", false);
        combo->select_item(static_cast<std::int32_t>(settings.video_export_interlace), true);
    }
    auto types = window.find_combo_box_view("videotype.combobox");
    if (types.get() != nullptr) {
        auto* const combo = types.get();
        combo->clear_items(false);
        combo->add_item("2D Standard", true);
        combo->add_item("360\xc2\xb0 Equirectangular", true);
        combo->select_item(static_cast<std::int32_t>(settings.video_export_type), true);
    }
    if (!vr) {
        window.set_view_visible("vr_perf_hud.checkbox", false);
        auto const& global = *settings_instance();
        engine::gui::Size const global_size = {.width = global.width, .height = global.height};
        fullscreen_mode_index =
            static_cast<std::int32_t>(renderer->find_display_mode(&fullscreen_modes, &global_size, global.bits_per_pixel, global.refresh_rate));
        std::vector<engine::gui::Size> candidate_sizes;
        for (auto const& candidate : window_sizes) {
            candidate_sizes.push_back({.width = candidate.width, .height = candidate.height});
        }
        window_size_index = engine::find_nearest_size(candidate_sizes, global_size);
        settings.display_mode = WindowDisplayMode::window;
        if (global.display_mode == WindowDisplayMode::exclusive_fullscreen) {
            if (fullscreen_mode_index != -1) {
                auto const mode_index = fullscreen_modes[static_cast<std::size_t>(fullscreen_mode_index)];
                auto const& modes = engine::display_modes();
                ASSERT_VECTOR_INDEX(mode_index, modes.size());
                auto const mode = modes[mode_index];
                settings.display_mode = WindowDisplayMode::exclusive_fullscreen;
                settings.bits_per_pixel = static_cast<std::int32_t>(mode.bits_per_pixel);
                settings.width = static_cast<std::int32_t>(mode.width);
                settings.height = static_cast<std::int32_t>(mode.height);
                settings.refresh_rate = display_mode_refresh_rate(mode);
            }
        } else if (global.display_mode == WindowDisplayMode::borderless_fullscreen && window_size_index != -1) {
            settings.display_mode = WindowDisplayMode::borderless_fullscreen;
            auto const& size = window_sizes[static_cast<std::size_t>(window_size_index)];
            settings.width = size.width;
            settings.height = size.height;
            settings.bits_per_pixel = global.bits_per_pixel;
            settings.refresh_rate = global.refresh_rate;
        }
    }
    auto display_modes = window.find_combo_box_view("setup.displaymode.combobox");
    if (display_modes.get() != nullptr) {
        auto* const combo = display_modes.get();
        combo->clear_items(false);
        combo->set_enabled(!vr);
        if (vr) {
            combo->add_item("VR", false);
        } else {
            if (borderless_instead_of_windowed()) {
                combo->add_item("Window", false);
                combo->add_item("Borderless Fullscreen", false);
            } else {
                combo->add_item("Window", false);
                combo->add_item("Borderless Fullscreen Window", false);
                combo->add_item("Exclusive Fullscreen Mode", false);
            }
            auto const mode = settings.display_mode;
            combo->select_item(
                !borderless_instead_of_windowed() && mode == WindowDisplayMode::exclusive_fullscreen ? 2 : (mode == WindowDisplayMode::borderless_fullscreen ? 1 : 0),
                false);
        }
        combo->refresh_items();
    }
    auto themes = window.find_combo_box_view("setup.guitheme.combobox");
    if (themes.get() != nullptr) {
        auto* const combo = themes.get();
        fill_option_combo(combo, gui_theme_options);
        combo->select_item(gui_theme_options.index_from_value(gui_theme_options.mapped_value(static_cast<std::uint8_t>(settings.gui_theme))), true);
    }
    auto graphics_apis = window.find_combo_box_view("setup.graphicsapi.combobox");
    if (graphics_apis.get() != nullptr) {
        auto* const combo = graphics_apis.get();
        fill_option_combo(combo, graphics_api_options);
        combo->select_item(graphics_api_options.index_from_value(static_cast<std::uint8_t>(settings.graphics_api)), true);
    }
    auto smooth_scrolling = window.find_combo_box_view("smoothscrolling.combobox");
    if (smooth_scrolling.get() != nullptr) {
        auto* const combo = smooth_scrolling.get();
        fill_option_combo(combo, smooth_scrolling_options);
        combo->select_item(smooth_scrolling_options.index_from_value(smooth_scrolling_options.mapped_value(static_cast<std::uint8_t>(settings.smooth_scrolling))), true);
    }
    window.set_view_visible("language.label", false);
    window.set_view_visible("setup.language.combobox", false);
    if (!developer_mode()) {
        window.set_view_visible("extradevdatafolder.textfield", false);
        window.set_view_visible("extradevdatafolder.label", false);
        window.set_view_visible("extradevdatafolder.button", false);
    }
    if (telemetry_server_set_by_command_line()) {
        window.set_view_enabled("telemetryserver.checkbox", false);
        window.set_view_text("telemetryserver.checkbox", "Enabled by Command-line");
        window.set_view_enabled("telemetryserverport.textfield", false);
    } else {
        window.set_view_text("telemetryserver.checkbox", "Enable");
        auto port = window.find_text_field_view("telemetryserverport.textfield");
        if (port.get() != nullptr) {
            port->set_integer_range(MINIMUM_TELEMETRY_PORT, UINT16_MAX);
        }
    }
    events_enabled = true;
    refresh_controls();
    update_video_export_controls();
    update_hrtf_controls(true);
}

}
