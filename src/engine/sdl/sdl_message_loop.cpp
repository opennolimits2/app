#include "engine/sdl/sdl_native.hpp"

#include "engine/application_callback_handler.hpp"
#include "engine/renderer.hpp"
#include "engine/sdl/sdl_input.hpp"
#include "engine/sdl/sdl_renderer.hpp"
#include "engine/sdl/sdl_renderer_state.hpp"

#include <atomic>
#include <cstdint>

namespace engine::sdl {

std::uint32_t application_event_type() {
    static auto const type = SDL_RegisterEvents(1);
    return type;
}

void post_application_event(ApplicationEventSubtype subtype, void* first_data, std::uint32_t second_data) {
    SDL_Event event = {};
    event.type = application_event_type();
    event.user.code = static_cast<std::int32_t>(subtype);
    event.user.data1 = first_data;
    event.user.data2 = reinterpret_cast<void*>(static_cast<std::uintptr_t>(second_data));
    SDL_PushEvent(&event);
}

}

namespace engine::sdl {

void SDLRenderer::render_if_visible() {
    if (application_hidden) {
        return;
    }
    paint();
}

void SDLRenderer::render_pending_frame() {
    auto const& window = renderer_state().window;
    if (!window.open || quit_requested()) {
        return;
    }
    auto const previous = std::atomic_ref{engine::Renderer::pending_frames}.fetch_sub(1, std::memory_order_relaxed);
    if (previous <= 0) {
        std::atomic_ref{engine::Renderer::pending_frames}.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    render_if_visible();
}

namespace {
constexpr std::uint32_t queued_event_batches = 9;

void accumulate_mouse_motion(SDL_Event& event) {
    if (event.type != SDL_EVENT_MOUSE_MOTION) {
        return;
    }
    SDL_Event next;
    while (SDL_PeepEvents(&next, 1, SDL_PEEKEVENT, SDL_EVENT_FIRST, SDL_EVENT_LAST) == 1 && next.type == SDL_EVENT_MOUSE_MOTION &&
           next.motion.windowID == event.motion.windowID && next.motion.which == event.motion.which) {
        SDL_PeepEvents(&next, 1, SDL_GETEVENT, SDL_EVENT_FIRST, SDL_EVENT_LAST);
        auto const relative_x = event.motion.xrel + next.motion.xrel;
        auto const relative_y = event.motion.yrel + next.motion.yrel;
        event = next;
        event.motion.xrel = relative_x;
        event.motion.yrel = relative_y;
    }
}

bool next_event(SDL_Event& event, bool skip_mouse_motion) {
    SDL_PumpEvents();
    if (!skip_mouse_motion) {
        if (!SDL_PollEvent(&event)) {
            return false;
        }
        accumulate_mouse_motion(event);
        return true;
    }
    if (SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_EVENT_FIRST, SDL_EVENT_MOUSE_MOTION - 1) == 1) {
        return true;
    }
    return SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_EVENT_MOUSE_MOTION + 1, SDL_EVENT_LAST) == 1;
}

bool wait_for_event(SDL_Event& event) {
    if (!SDL_WaitEvent(&event)) {
        return false;
    }
    accumulate_mouse_motion(event);
    return true;
}
}

bool SDLRenderer::process_messages(bool wait) {
    auto& state = renderer_state();
    ++state.message_depth;
    SDL_Event event;
    if (wait && !quit_requested()) {
        ++state.event_nesting;
        auto const received = wait_for_event(event);
        --state.event_nesting;
        if (received) {
            process_event(&event);
        }
    }
    std::uint32_t batches = 0;
    while (true) {
        auto const received = next_event(event, false);
        if (received) {
            process_event(&event);
        }
        auto const more = received && batches < queued_event_batches;
        ++batches;
        if (!more) {
            break;
        }
    }
    render_pending_frame();
    auto const quit = quit_requested();
    if (state.message_depth != 0) {
        --state.message_depth;
        if (quit) {
            quit_requested() = false;
        }
    }
    return quit != 0;
}

std::int32_t SDLRenderer::run() {
    auto& state = renderer_state();
    auto const& window = state.window;
    auto const was_active = application_active;
    std::int32_t expected = 0;
    std::atomic_ref{engine::Renderer::pending_frames}.compare_exchange_strong(expected, 1, std::memory_order_relaxed);
    quit_requested() = false;
    state.exit_code = 0;
    state.message_depth = 0;
    if (renderer_ready) {
        renderer_listener()->on_activated();
    }
    if (!quit_requested()) {
        auto cursor_released = false;
        auto active = was_active;
        SDL_Event event;
        while (true) {
            auto quit = false;
            if (application_active != active) {
                if (application_active) {
                    if (cursor_released) {
                        state.restore_relative_mouse = true;
                    }
                    if (state.relative_mouse_mode) {
                        center_cursor();
                        SDL_SetWindowRelativeMouseMode(sdl::native_window(window), true);
                    }
                    cursor_released = false;
                } else {
                    SDL_SetWindowRelativeMouseMode(sdl::native_window(window), false);
                    if (get_cursor_hide_count() != 0) {
                        do {
                            show_cursor();
                        } while (get_cursor_hide_count() != 0);
                        cursor_released = true;
                    }
                }
                active = application_active;
                quit = quit_requested();
            }
            state.filter_mouse_motion = false;
            auto received = false;
            auto skip_events = false;
            if (window.open && !quit) {
                auto const previous = std::atomic_ref{engine::Renderer::pending_frames}.fetch_sub(1, std::memory_order_relaxed);
                if (previous > 0) {
                    render_if_visible();
                    received = next_event(event, false);
                    quit = quit_requested();
                    skip_events = !received;
                } else {
                    quit = false;
                    std::atomic_ref{engine::Renderer::pending_frames}.fetch_add(1, std::memory_order_relaxed);
                }
            }
            if (!skip_events && !quit) {
                std::int32_t processed = 0;
                while (true) {
                    if (!received) {
                        ++state.event_nesting;
                        received = wait_for_event(event);
                        --state.event_nesting;
                    }
                    if (received) {
                        process_event(&event);
                        if (processed > 8) {
                            break;
                        }
                        ++processed;
                    }
                    if (quit_requested()) {
                        break;
                    }
                    received = next_event(event, state.filter_mouse_motion);
                    if (!received || quit_requested()) {
                        break;
                    }
                }
            }
            if (quit_requested()) {
                break;
            }
        }
    }
    return state.exit_code;
}

}
