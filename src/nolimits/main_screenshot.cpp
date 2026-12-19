#include "engine/color.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/file_path.hpp"
#include "engine/hsb_color.hpp"
#include "engine/system.hpp"
#include "engine/text_format.hpp"
#include "nolimits/dynamic_day_sim.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/user_interface.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {

namespace {

std::tm capture_time_cache{};
std::uint8_t capture_time_cache_valid = 0;
constexpr std::int32_t application_data_kind = 1;

}

void recover_screenshot_pixel(std::uint32_t& black_pixel, std::uint32_t white_pixel, bool swapped_channels) {
    engine::PackedColor black{.channels = black_pixel};
    engine::PackedColor const white{.channels = white_pixel};
    if (black.red() == white.red() && black.green() == white.green() && black.blue() == white.blue()) {
        black.set_channel(3, 0xff);
        black_pixel = black.channels;
        return;
    }
    std::size_t const first = swapped_channels ? 2 : 0;
    std::size_t const last = swapped_channels ? 0 : 2;
    engine::PackedColor black_color = {.channels = static_cast<std::uint32_t>(black.channel(first)) | (static_cast<std::uint32_t>(black.green()) << 8) |
                                                 (static_cast<std::uint32_t>(black.channel(last)) << 16) | 0xff000000};
    engine::PackedColor white_color = {.channels = static_cast<std::uint32_t>(white.channel(first)) | (static_cast<std::uint32_t>(white.green()) << 8) |
                                                 (static_cast<std::uint32_t>(white.channel(last)) << 16) | 0xff000000};
    engine::HsbColor black_hsb;
    engine::HsbColor white_hsb;
    black_color.hsb(&black_hsb);
    white_color.hsb(&white_hsb);
    auto const difference = std::fabs(black_hsb.brightness - white_hsb.brightness);
    auto const scaled = difference * -1.01f;
    engine::PackedColor result;
    result.set_interpolated(black_color.channels, white_color.channels, 0.5f, true);
    result.set_alpha_fraction(1.0f + scaled);
    black.set_channel(first, result.red());
    black.set_channel(1, result.green());
    black.set_channel(last, result.blue());
    black.set_channel(3, result.alpha());
    black_pixel = black.channels;
}

void build_capture_path(std::int32_t kind, char const* base_name, bool with_timestamp, engine::FilePath* result) {
    std::tm local;
    engine::System::current_local_time(nullptr, &local, nullptr, nullptr);
    auto& cache = capture_time_cache;
    auto& cache_valid = capture_time_cache_valid;
    if (cache_valid != 1) {
        cache_valid = 1;
    } else if (local.tm_year == cache.tm_year) {
        while (local.tm_mon == cache.tm_mon && local.tm_mday == cache.tm_mday && local.tm_hour == cache.tm_min && local.tm_sec == cache.tm_min) {
            engine::System::sleep(100);
            engine::System::current_local_time(nullptr, &local, nullptr, nullptr);
            if (local.tm_year != cache.tm_year) {
                break;
            }
        }
    }
    cache = local;
    engine::FilePath const* directory = nullptr;
    if (kind == application_data_kind) {
        directory = application_data_path().text.empty() ? &default_browser_directory() : &application_data_path();
    } else {
        directory = settings()->screenshot_path.text.empty() ? &default_browser_directory() : &settings()->screenshot_path;
    }
    result->assign(*directory);
    std::string name;
    if (with_timestamp) {
        engine::format_text(name, "%s-%04d-%02d-%02d-%02d-%02d-%02d", base_name, local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                          local.tm_hour, local.tm_min, local.tm_sec);
    } else {
        name.assign(base_name);
    }
    result->append_component(name.c_str());
}

}
