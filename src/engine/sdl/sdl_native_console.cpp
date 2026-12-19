#include "engine/sdl/sdl_native_console.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mutex_scope.hpp"
#include "engine/system.hpp"
#include "engine/utf16_encoding.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <optional>
#include <string>
#include <utility>

namespace engine::sdl {

namespace {

constexpr std::uint32_t LAST_CODE_POINT = 0x10ffff;
constexpr std::uint32_t FIRST_SURROGATE = 0xd800;
constexpr std::uint32_t LAST_SURROGATE = 0xdfff;
constexpr ConsoleTextColor CONTROL_TEXT_COLOR = {.red = 0.0f, .green = 0.0f, .blue = 0.0f, .alpha = 0.8471f};
constexpr ConsoleTextColor SYSTEM_GREEN_COLOR = {.red = 0.2039f, .green = 0.7804f, .blue = 0.349f, .alpha = 1.0f};
constexpr ConsoleTextColor SYSTEM_ORANGE_COLOR = {.red = 1.0f, .green = 0.5529f, .blue = 0.1569f, .alpha = 1.0f};
constexpr ConsoleTextColor SYSTEM_RED_COLOR = {.red = 1.0f, .green = 0.2196f, .blue = 0.2353f, .alpha = 1.0f};

}

IntrusivePointer<SDLNativeConsoleFrontEnd>& SDLNativeConsoleFrontEnd::instance() {
    static IntrusivePointer<SDLNativeConsoleFrontEnd> front_end;
    return front_end;
}

std::optional<std::u16string> SDLNativeConsoleFrontEnd::make_string(char const* text, std::size_t length) {
    std::u16string converted;
    converted.reserve(length);
    for (std::size_t index = 0; index < length;) {
        auto const lead = static_cast<std::uint8_t>(text[index]);
        std::uint32_t code_point = lead;
        std::size_t count = 1;
        std::uint32_t minimum = 0;
        if (lead >= 0x80) {
            if ((lead & 0xe0) == 0xc0) {
                code_point = lead & 0x1fu;
                count = 2;
                minimum = 0x80;
            } else if ((lead & 0xf0) == 0xe0) {
                code_point = lead & 0x0fu;
                count = 3;
                minimum = 0x800;
            } else if ((lead & 0xf8) == 0xf0) {
                code_point = lead & 0x07u;
                count = 4;
                minimum = 0x10000;
            } else {
                return std::nullopt;
            }
        }
        if (index + count > length) {
            return std::nullopt;
        }
        for (std::size_t offset = 1; offset < count; ++offset) {
            auto const continuation = static_cast<std::uint8_t>(text[index + offset]);
            if ((continuation & 0xc0) != 0x80) {
                return std::nullopt;
            }
            code_point = (code_point << 6) | (continuation & 0x3fu);
        }
        if (code_point < minimum || code_point > LAST_CODE_POINT || (code_point >= FIRST_SURROGATE && code_point <= LAST_SURROGATE)) {
            return std::nullopt;
        }
        Utf16Encoding encoding;
        auto const units = encoding.encode_utf16(code_point);
        for (std::int32_t unit = 0; unit < units; ++unit) {
            converted.push_back(static_cast<char16_t>(encoding.units[static_cast<std::size_t>(unit)]));
        }
        index += count;
    }
    return converted;
}

SDLNativeConsoleFrontEnd::SDLNativeConsoleFrontEnd(Console* console, bool visible) : NativeConsoleFrontEnd(console) {
    window_controller = std::make_unique<NativeConsoleWindowController>();
    if (visible) {
        window_controller->show_window();
    }
}

SDLNativeConsoleFrontEnd::~SDLNativeConsoleFrontEnd() {
    if (instance().get() == this) {
        instance().release_ownership();
    }
}

void SDLNativeConsoleFrontEnd::show() {
    MutexScope const scope(mutex);
    window_controller->show_window();
}

void SDLNativeConsoleFrontEnd::print_line(LogLevel level, std::string const& line) {
    ASSERT(is_main_thread());
    auto text = make_string(line.data(), line.size());
    ConsoleTextColor color;
    switch (level) {
    case LogLevel::discarded:
    case LogLevel::notice:
    case LogLevel::network:
        color = CONTROL_TEXT_COLOR;
        break;
    case LogLevel::verbose:
        color = SYSTEM_GREEN_COLOR;
        break;
    case LogLevel::warning:
        color = SYSTEM_ORANGE_COLOR;
        break;
    case LogLevel::error:
        color = SYSTEM_RED_COLOR;
        break;
    default: {
        auto const packed = console_level_color(level, false);
        color = {.red = static_cast<float>(packed & 0xff) / 255.0f,
                 .green = static_cast<float>((packed >> 8) & 0xff) / 255.0f,
                 .blue = static_cast<float>((packed >> 16) & 0xff) / 255.0f,
                 .alpha = 1.0f};
        break;
    }
    }
    {
        MutexScope const scope(mutex);
        window_controller->add_text(text.has_value() ? std::move(*text) : std::u16string(), color, level == LogLevel::warning,
                                    level == LogLevel::error, level == LogLevel::verbose, false);
    }
}

void SDLNativeConsoleFrontEnd::close() {
    MutexScope const scope(mutex);
    window_controller->close();
}

bool SDLNativeConsoleFrontEnd::process_event(SDL_Event const& event) {
    auto* const front_end = instance().get();
    if (front_end == nullptr) {
        return false;
    }
    MutexScope const scope(front_end->mutex);
    return front_end->window_controller->process_event(event);
}

}

namespace engine {

void System::deinitialize_platform() {
    sdl::SDLNativeConsoleFrontEnd::instance().reset();
}

IntrusivePointer<ConsoleFrontEnd> create_native_console(Console* console, char const*, bool show) {
    auto& instance = sdl::SDLNativeConsoleFrontEnd::instance();
    if (instance == nullptr) {
        instance.reset(new sdl::SDLNativeConsoleFrontEnd(console, show));
    }
    return IntrusivePointer<ConsoleFrontEnd>::retained(instance.get());
}

}
