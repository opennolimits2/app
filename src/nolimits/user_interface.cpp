#include "nolimits/user_interface.hpp"

#include "engine/console.hpp"
#include "engine/console_front_end.hpp"
#include "engine/display_mode.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_console_window.hpp"
#include "engine/gui/gui_default_paths.hpp"
#include "engine/gui/gui_font_cache.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_material_pass.hpp"
#include "engine/gui/gui_parameters.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/texture_glyph_font.hpp"
#include "engine/job_state.hpp"
#include "engine/localization.hpp"
#include "engine/log_function.hpp"
#include "engine/native_console_front_end.hpp"
#include "engine/renderer.hpp"
#include "engine/system.hpp"
#include "nolimits/application.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/new_setup_panel.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/queued_message_list.hpp"
#include "nolimits/settings.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace nolimits {
namespace {
constexpr std::size_t PARK_BROWSER_INDEX = 0;
constexpr engine::gui::GlyphFontLayout message_font_layout = {.baseline = 0.797f, .cap_height = 0.626f, .x_height = 0.466f};
constexpr std::array<float, 5> message_line_heights = {22.0f, 28.0f, 34.0f, 38.0f, 43.0f};
constexpr engine::gui::GlyphFontLayout editor_axis_font_layout = {.baseline = 0.8f, .cap_height = 0.518f, .x_height = 0.376f};
constexpr std::array<float, 7> editor_axis_line_heights = {21.0f, 25.0f, 30.0f, 32.0f, 37.0f, 40.0f, 45.0f};

constexpr std::array<float, 7> GUI_SCALE_FACTORS = {1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 1.25f, 1.75f};

constexpr std::array<std::string_view, 26> DEFAULT_PATH_NAMES = {
    "nolimits::browsesaveelementfile",
    "nolimits::savelayersetup",
    "nolimits::savewatersetup",
    "nolimits::browseforcevectordesignfile",
    "nolimits::browseparks",
    "nolimits::browsepark",
    "nolimits::browsepackage",
    "nolimits::browsetexture",
    "nolimits::browsepreviewimage",
    "nolimits::browsescenery",
    "nolimits::browseenvironment",
    "nolimits::browseelement",
    "nolimits::browseadditionalfiles",
    "nolimits::browseoverlayimage",
    "nolimits::browsesoundfile",
    "nolimits::browsewatersetup",
    "nolimits::browselayersetup",
    "nolimits::browseroverlayfile",
    "nolimits::browsetracksplinefile",
    "nolimits::browseformulaelementfile",
    "nolimits::browsepreviewimage",
    "nolimits::browserimporttrack",
    "nolimits::browsescriptfile",
    "nolimits::browseresourcefile",
    "nolimits::browsematerialfile",
    "nolimits::browseotherfiles",
};

float nearest_line_height(std::span<float const> line_heights, float size) {
    return *std::ranges::min_element(line_heights, {}, [size](float line_height) { return std::fabs(line_height - size); });
}
}

std::shared_ptr<engine::gui::TextureGlyphFont> load_glyph_font(char const* name, float size) {
    auto* const pass = static_cast<engine::gui::GuiMaterialPass*>(engine::gui::gui_material_pass());
    if (std::strcmp(name, "message") == 0) {
        if (size == 0.0f) {
            size = engine::gui::scale() * 22.0f;
        }
        auto const path = engine::gui::bundled_font_path(engine::gui::FontFamily::sans, true, false);
        return engine::gui::load_font_file(pass, &path, nearest_line_height(message_line_heights, size), message_font_layout);
    }
    if (std::strcmp(name, "editoraxis") == 0) {
        if (size == 0.0f) {
            size = engine::gui::scale() * 21.0f;
        }
        auto const path = engine::gui::bundled_font_path(engine::gui::FontFamily::sans, false, false);
        return engine::gui::load_font_file(pass, &path, nearest_line_height(editor_axis_line_heights, size), editor_axis_font_layout);
    }
    return {};
}

namespace {
void create_status_window() {
    status_window_owner().reset(new engine::gui::GuiConsoleWindow());
    status_window_owner()->restore_rect("F4051E32-8030-4AE1-A064-AC29353C4747", true);
}

void recreate_status_window() {
    auto& status = status_window_owner();
    if (status == nullptr) {
        return;
    }
    auto const was_visible = status->is_open();
    if (was_visible) {
        status->hide();
        if (status != nullptr && status->is_open()) {
            status->hide();
        }
    }
    status->remember_rect("F4051E32-8030-4AE1-A064-AC29353C4747");
    status.reset();
    if (status == nullptr) {
        create_status_window();
    }
    if (!was_visible || status == nullptr) {
        return;
    }
    if (status->is_open()) {
        status->bring_to_front();
        return;
    }
    status->show();
}
}

engine::FilePath localization_directory() {
    return engine::FilePath("base:data/gui/localization");
}

float gui_scale_factor(engine::Renderer* renderer, bool head_mounted, bool stereo, std::uint8_t interface_scale, engine::gui::Size const* size) {
    auto const fullscreen_mode = engine::window_fullscreen_mode();
    auto const desktop = renderer->get_desktop_display_mode();
    auto const windowed = fullscreen_mode != engine::FullscreenMode::native && fullscreen_mode != engine::FullscreenMode::exclusive;
    auto const width = head_mounted || !windowed ? size->width : static_cast<std::int32_t>(desktop.width);
    auto const height = head_mounted || !windowed ? size->height : static_cast<std::int32_t>(desktop.height);
    float scale = 0.0f;
    if (head_mounted) {
        auto const horizontal = static_cast<float>(width) / 1920.0f;
        auto const vertical = static_cast<float>(height) / 1080.0f;
        scale = std::max(std::min(vertical, horizontal), 1.0f);
    } else {
        auto const zoom_index = static_cast<std::size_t>(interface_scale) - 1;
        auto const zoom = zoom_index < GUI_SCALE_FACTORS.size() ? GUI_SCALE_FACTORS[zoom_index] : 1.0f;
        scale = std::max(engine::System::display_scale_factor(), 1.0f) * zoom;
    }
    if (stereo) {
        scale = std::max(scale, 2.0f);
    }
    auto const limited = std::fmin(scale, 4.0f * std::max(engine::System::display_scale_factor(), 1.0f));
    auto const result = scale > 1.0f ? limited : 1.0f;
    auto const horizontal_limit = static_cast<float>(width) / 800.0f;
    auto const vertical_limit = static_cast<float>(height) / 600.0f;
    auto const limit = std::max(std::min(vertical_limit, horizontal_limit), 1.0f);
    return result > limit ? limit : result;
}

std::string gui_theme_name(GuiTheme theme) {
    std::string name;
    if (theme == GuiTheme::automatic) {
        theme = engine::System::dark_theme_active() ? GuiTheme::dark : GuiTheme::light;
    }
    if (theme == GuiTheme::dark) {
        name.assign("dark");
    }
    return name;
}

bool Main::font_smoothing_active(engine::Renderer* renderer, bool enabled, engine::gui::GuiLayout const* layout) {
    if (renderer == nullptr || !enabled) {
        return false;
    }
    if (stereo_mode()) {
        return false;
    }
    if (head_mounted_mode() != 0) {
        return false;
    }
    if (!renderer->window_matches_display()) {
        return false;
    }
    auto const fullscreen_mode = engine::window_fullscreen_mode();
    if (fullscreen_mode != engine::FullscreenMode::native && fullscreen_mode != engine::FullscreenMode::exclusive) {
        return engine::System::lcd_font_smoothing_supported();
    }
    auto const mode = renderer->get_current_display_mode();
    auto const width = static_cast<std::int32_t>(mode.width);
    auto const height = static_cast<std::int32_t>(mode.height);
    if (layout->size.width == width) {
        if (layout->size.height == height) {
            return engine::System::lcd_font_smoothing_supported();
        }
        if (fullscreen_mode == engine::FullscreenMode::native && layout->size.height < height) {
            return engine::System::lcd_font_smoothing_supported();
        }
        return false;
    }
    if (fullscreen_mode == engine::FullscreenMode::native && layout->size.height == height && layout->size.width < width) {
        return engine::System::lcd_font_smoothing_supported();
    }
    return false;
}

void Main::set_font_smoothing(bool enabled) {
    if (!engine::gui::is_initialized()) {
        return;
    }
    auto* const renderer = engine::Renderer::instance();
    if (renderer == nullptr) {
        return;
    }
    engine::gui::set_font_smoothing(font_smoothing_active(renderer, enabled, &engine::gui::current_parameters()->layout));
}

bool set_gui_theme(GuiTheme theme) {
    if (!engine::gui::is_initialized()) {
        return false;
    }
    auto const name = gui_theme_name(theme);
    auto const changed = name != engine::gui::current_parameters()->skin_variant;
    if (changed) {
        engine::gui::set_skin_variant(name);
        dark_clear_color_requested_storage() = engine::gui::is_dark_skin();
    }
    return changed;
}

bool set_gui_scale(std::uint8_t interface_scale) {
    if (!engine::gui::is_initialized()) {
        return false;
    }
    auto* const renderer = engine::Renderer::instance();
    if (renderer == nullptr) {
        return false;
    }
    auto const factor = gui_scale_factor(renderer, head_mounted_mode() != 0, stereo_mode(), interface_scale, &engine::gui::current_parameters()->layout.size);
    if (factor == engine::gui::scale()) {
        return false;
    }
    engine::gui::set_scale(factor);
    recreate_status_window();
    MainCommandQueue::instance_owner().reset();
    MainCommandQueue::instance_owner() = std::make_unique<MainCommandQueue>();
    engine::JobState job;
    save_and_release_browser_windows(job);
    return true;
}

void shutdown_user_interface() {
    MainCommandQueue::instance_owner().reset();
    if (auto* timer = status_timer_storage.get(); timer != nullptr) {
        engine::gui::unregister_timer(timer);
        status_timer_storage.reset();
    }
    engine::JobState job;
    save_and_release_browser_windows(job);
    HelpBrowser::instance_owner().reset();
    NewSetupPanel::release_instance();
    auto& default_paths = settings_instance()->default_paths;
    default_paths.clear();
    auto const default_path_total = engine::gui::GuiDefaultPaths::instance().count();
    for (std::size_t index = 0; index < default_path_total; ++index) {
        auto& entry = settings_instance()->default_paths.emplace_back();
        engine::gui::GuiDefaultPaths::instance().entry_at(index, &entry.name, &entry.path);
    }
    if (auto* status = status_window(); status != nullptr) {
        if (status->is_open()) {
            status->hide();
        }
        status->remember_rect("F4051E32-8030-4AE1-A064-AC29353C4747");
        status_window_owner().reset();
    }
    set_gui_mouse_mode(0);
    engine::gui::deinitialize(job);
    engine::release_localization();
    dark_clear_color_requested_storage() = 0;
}

void save_and_release_browser_windows(engine::JobState& job) {
    auto& windows = browser_windows;
    for (std::size_t index = 0; index < windows.size(); ++index) {
        if (windows[index] == nullptr) {
            continue;
        }
        windows[index]->save_settings(job, true);
        windows[index].reset();
        if (index == PARK_BROWSER_INDEX) {
            park_browser_initialized = 0;
        }
    }
}

void update_main_command_queue(MainCommandQueue* queue, std::uint32_t time) {
    auto* const messages = queue->messages.get();
    auto* const list = messages->first_message_list.get();
    if (list == nullptr || list->messages.empty()) {
        return;
    }
    if (time -static_cast<std::uint32_t>(messages->last_flush_time) <= list->delay) {
        return;
    }
    drain_queued_messages(list, &messages->completed_messages);
}

void flush_main_command_queue(MainCommandQueue* queue) {
    auto* const messages = queue->messages.get();
    auto* const list = messages->first_message_list.get();
    if (list == nullptr) {
        return;
    }
    if (list->messages.empty()) {
        return;
    }
    drain_queued_messages(list, &messages->completed_messages);
}

void dismiss_main_message(MainCommandQueue* queue, std::uint32_t message) {
    auto* const messages = queue->messages.get();
    if (messages->message_counter != message) {
        return;
    }
    auto* const list = messages->first_message_list.get();
    if (list == nullptr || list->messages.empty()) {
        return;
    }
    drain_queued_messages(list, &messages->completed_messages);
}

void update_status_window(std::uint32_t time) {
    if (auto* window = status_window(); window != nullptr) {
        if (auto const alert = status_window_new_messages(window); alert != engine::gui::ConsoleAlert{}) {
            auto errors_suppressed = false;
            auto warnings_shown = true;
            if (auto const* settings = settings_instance(); settings != nullptr) {
                auto const shown = settings->errors_and_warnings;
                if (shown == MessageWindowPolicy::no_package_messages) {
                    auto const* package = park_package.get();
                    warnings_shown = package == nullptr;
                    errors_suppressed = package != nullptr;
                } else if (shown == MessageWindowPolicy::no_package_warnings) {
                    warnings_shown = park_package == nullptr;
                }
            }
            if ((alert == engine::gui::ConsoleAlert::error && !errors_suppressed) || (alert == engine::gui::ConsoleAlert::warning && warnings_shown)) {
                show_status_window();
            }
        }
    }
    if (auto* queue = MainCommandQueue::instance(); queue != nullptr) {
        update_main_command_queue(queue, time);
    }
    if (auto* editor = editor_instance.get(); editor != nullptr) {
        editor->update_idle(time);
    }
}

void Main::initialize_user_interface(engine::gui::Rect const* viewport, engine::gui::GuiLayout const* layout) {
    engine::FilePath fallback_localization;
    engine::FilePath localization;
    engine::JobState job;
    engine::leveled_log()(engine::LogLevel::detail, "%s", "InitUserInterface...\n");
    fallback_localization = localization_directory();
    fallback_localization.append_component("english");
    localization = localization_directory();
    localization.append_component(settings_instance()->language.c_str());
    engine::load_localization(job, fallback_localization, localization);
    engine::gui::GuiParameters parameters{};
    parameters.viewport = *viewport;
    parameters.layout = *layout;
    auto const head_mounted = head_mounted_mode();
    parameters.head_mounted = head_mounted;
    auto* renderer = engine::Renderer::instance();
    auto const size = layout->size;
    parameters.scale_factor = gui_scale_factor(renderer, head_mounted != 0, stereo_mode(), settings_instance()->interface_scale, &size);
    if (parameters.scale_factor != 1.0f) {
        engine::log_at_level(engine::LogLevel::detail)("Using High DPI GUI Scale Factor: %f\n", static_cast<double>(parameters.scale_factor));
    }
    parameters.skin_variant = gui_theme_name(settings_instance()->gui_theme);
    parameters.skin_path = engine::FilePath("base:data/skin/default.xml");
    parameters.settings_path = mutable_application_data_path();
    parameters.settings_path.append_component("nolimits2_guisettings.xml");
    parameters.font_smoothing = font_smoothing_active(renderer, settings_instance()->font_smoothing_enabled != 0, layout);
    if (!engine::gui::initialize(job, parameters)) {
        engine::log_at_level(engine::LogLevel::error)("Error while initializing GUI: \"%s\"\n", job.content().first_error_message.c_str());
        engine::report_error("Error while initializing GUI", false);
    }
    dark_clear_color_requested_storage() = engine::gui::is_dark_skin();
    auto show_status = false;
    engine::console_mutex().lock();
    if (auto* console = engine::console_instance.get(); console != nullptr) {
        show_status = console->has_fatal_messages() || console->has_error_messages();
    }
    engine::console_mutex().unlock();
    if (status_window() == nullptr) {
        create_status_window();
    }
    if (show_status || settings_instance()->console_opened != 0) {
        status_window()->show();
    }
    update_native_console();
    auto& default_paths = engine::gui::GuiDefaultPaths::instance();
    for (auto const& entry : settings_instance()->default_paths) {
        default_paths.remember_default_path(entry.name, entry.path);
    }
    for (auto const name : DEFAULT_PATH_NAMES) {
        default_paths.set_default_path_if_absent(name, default_browser_directory());
    }
    if (status_timer_storage == nullptr) {
        status_timer_storage = engine::gui::make_function_timer_callback(&update_status_window);
    }
    engine::gui::register_timer(status_timer_storage.get());
    if (MainCommandQueue::instance_owner() == nullptr) {
        MainCommandQueue::instance_owner() = std::make_unique<MainCommandQueue>();
    }
}

std::uint8_t& dark_clear_color_requested_storage() {
    static std::uint8_t requested = 0;
    return requested;
}

bool dark_clear_color_requested() {
    return dark_clear_color_requested_storage();
}

engine::IntrusivePointer<engine::gui::Window>& status_window_owner() {
    static engine::IntrusivePointer<engine::gui::Window> window;
    return window;
}

engine::gui::Window* status_window() {
    return status_window_owner().get();
}

void update_native_console() {
    auto* const console = engine::native_console().get();
    if (console == nullptr) {
        return;
    }
    static_cast<engine::NativeConsoleFrontEnd*>(console)->close();
}

}
