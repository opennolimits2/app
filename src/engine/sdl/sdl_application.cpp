#include "engine/sdl/sdl_application.hpp"
#include "engine/console_front_end.hpp"

#include "engine/application_callback_handler.hpp"
#include "engine/renderer.hpp"
#include "engine/sdl/sdl_native.hpp"
#include "engine/sdl/sdl_renderer_state.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <cctype>
#include <clocale>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace engine::sdl {

namespace {

char const* const open_file_from_finder = "--openfile_from_finder";

bool update_key_pressed(KeyCode key, std::int32_t scan_code, bool pressed) {
    if (pressed == is_key_pressed(key)) {
        return false;
    }
    set_key_pressed(key, scan_code, pressed);
    return true;
}

void update_modifier_key(KeyCode key, std::int32_t scan_code, bool pressed) {
    if (update_key_pressed(key, scan_code, pressed)) {
        renderer_listener()->on_key(key, scan_code, pressed ? KeyAction::pressed : KeyAction::released);
    }
}
}

void update_modifier_keys(ModifierMask modifier_flags) {
    update_modifier_key(KeyCode::control, 0x46, has_flag(modifier_flags, ModifierMask::control));
    update_modifier_key(KeyCode::alt, 0x47, has_flag(modifier_flags, ModifierMask::option));
    update_modifier_key(KeyCode::shift, 0x3a, has_flag(modifier_flags, ModifierMask::shift));
    update_modifier_key(KeyCode::command, 0x68, has_flag(modifier_flags, ModifierMask::command));
    update_key_pressed(KeyCode::caps_lock, 0, has_flag(modifier_flags, ModifierMask::caps_lock));
}

ApplicationState& ApplicationState::instance() {
    static ApplicationState state;
    return state;
}

SpinLock& locale_lock() {
    static SpinLock lock;
    return lock;
}

SpinLock& local_time_lock() {
    static SpinLock lock;
    return lock;
}

}

namespace engine {

void apply_classic_locale() {
    auto& lock = sdl::locale_lock();
    lock.lock();
    if (System::decimal_separator_style() == System::DecimalSeparatorStyle::comma) {
        std::setlocale(LC_ALL, "C");
        auto const& comma_locale = sdl::comma_numeric_locale_name();
        if (!comma_locale.empty()) {
            std::setlocale(LC_NUMERIC, comma_locale.c_str());
        }
    } else {
        std::setlocale(LC_ALL, "C");
    }
    lock.unlock();
}

std::int32_t run_platform_main(ApplicationMain* application, std::int32_t argument_count, char** arguments, std::initializer_list<std::string_view> opened_file_extensions) {
    auto& state = sdl::ApplicationState::instance();
    state.application = application;
    state.arguments.reserve(static_cast<std::size_t>(argument_count));
    for (std::int32_t index = 0; index < argument_count; ++index) {
        if (std::strcmp(arguments[index], sdl::open_file_from_finder) == 0) {
            ++index;
            continue;
        }
        state.arguments.emplace_back(arguments[index]);
    }
    main_thread_handle() = std::this_thread::get_id();
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        std::fprintf(stderr, "SDL game controller support unavailable: %s\n", SDL_GetError());
    }
    SDL_PumpEvents();
    SDL_Event event;
    while (SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_EVENT_DROP_FILE, SDL_EVENT_DROP_FILE) == 1) {
        auto const* const file = event.drop.data;
        if (file == nullptr) {
            continue;
        }
        std::string name = file;
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
        if (std::ranges::none_of(opened_file_extensions, [&](std::string_view extension) { return name.ends_with(extension); })) {
            continue;
        }
        state.arguments.emplace_back(sdl::open_file_from_finder);
        state.arguments.emplace_back(file);
    }
    engine::sdl::application_active = true;
    auto const result = state.application(&state.arguments);
    std::vector<std::string>().swap(state.arguments);
    SDL_Quit();
    std::exit(result);
}

}
