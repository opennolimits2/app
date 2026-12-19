#include "engine/fatal_exception.hpp"

#include "engine/console_front_end.hpp"
#include "engine/engine_init_parameters.hpp"
#include "engine/fatal_error.hpp"
#include "engine/log_function.hpp"
#include "engine/quit_program_while_device_lost_exception.hpp"
#include "engine/renderer.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/system.hpp"
#include "engine/terminate_program_exception.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <new>
#include <string>

namespace engine {

namespace {

constexpr std::size_t MAXIMUM_REPORTED_STACK_FRAMES = 8;

[[noreturn]] void wait_forever() {
    for (;;) {
        System::sleep(10000);
    }
}

void prepare_renderer_for_fatal_dialog() {
    if (!is_main_thread()) {
        return;
    }
    if (auto* const renderer = Renderer::instance(); renderer != nullptr) {
        renderer->minimize_window();
    }
}

void mark_fatal_shutdown() {
    fatal_shutdown_started() = 1;
    fatal_shutdown_on_main_thread() = is_main_thread();
    prepare_renderer_for_fatal_dialog();
}

[[noreturn]] void show_fatal_message_and_abort(char const* message) {
    System::show_message_box(System::MessageBoxStyle::ok | System::MessageBoxStyle::critical, EngineInitParameters::instance().fatal_error_title.c_str(),
                             message);
    std::abort();
}

}

void report_fatal_runtime_exception(RuntimeException const& exception) {
    if (dynamic_cast<QuitProgramWhileDeviceLostException const*>(&exception) != nullptr) {
        return;
    }
    auto const* const terminate = dynamic_cast<TerminateProgramException const*>(&exception);
    auto const previous = fatal_report_count().fetch_add(1);
    if (previous != 0) {
        wait_forever();
    }
    if (terminate != nullptr) {
        mark_fatal_shutdown();
        show_fatal_message_and_abort(exception.what());
    }
    mark_fatal_shutdown();
    std::string message = "Exception: ";
    message.append(exception.what());
    auto const& stack_trace = exception.stack_trace;
    if (!stack_trace.empty()) {
        message.append(" at...\n\n");
        auto const count = std::min(stack_trace.size(), MAXIMUM_REPORTED_STACK_FRAMES);
        for (std::size_t index = 0; index != count; ++index) {
            message.append(stack_trace[index]);
            if (index + 1 < count) {
                message.append("\n");
            }
        }
        if (count < stack_trace.size()) {
            message.append("\n...");
        }
    }
    log_detail("%s\n", exception.what());
    if (!stack_trace.empty()) {
        log_leveled(LogLevel::system, "%s", "Callstack..\n");
        for (auto const& frame : stack_trace) {
            log_system("%s\n", frame.c_str());
        }
        log_detail("\n");
    }
    show_fatal_message_and_abort(message.c_str());
}

void report_fatal_exception(std::exception const& exception) {
    auto const out_of_memory = dynamic_cast<std::bad_alloc const*>(&exception) != nullptr;
    auto const previous = fatal_report_count().fetch_add(1);
    if (previous != 0) {
        wait_forever();
    }
    mark_fatal_shutdown();
    if (out_of_memory) {
        show_fatal_message_and_abort("Out of memory");
    }
    std::string message = "Exception: ";
    message.append(exception.what());
    show_fatal_message_and_abort(message.c_str());
}

void report_fatal_unknown_exception() {
    if (fatal_report_count().fetch_add(1) != 0) {
        wait_forever();
    }
    if (fatal_report_count().fetch_add(1) == 0) {
        fatal_shutdown_started() = 1;
        fatal_shutdown_on_main_thread() = is_main_thread();
    }
    prepare_renderer_for_fatal_dialog();
    show_fatal_message_and_abort("Unknown exception");
}

std::uint8_t& fatal_shutdown_on_main_thread() {
    static std::uint8_t on_main_thread = 0;
    return on_main_thread;
}

std::atomic<std::int32_t>& fatal_report_count() {
    static std::atomic<std::int32_t> count = 0;
    return count;
}

std::uint8_t& fatal_shutdown_started() {
    static std::uint8_t started = 0;
    return started;
}

}
