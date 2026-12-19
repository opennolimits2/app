#include "nolimits/main_run.hpp"

#include "engine/allege.hpp"
#include "engine/application_callback_handler.hpp"
#include "engine/last_error.hpp"
#include "engine/log_function.hpp"
#include "nolimits/main.hpp"
#include "nolimits/setup_dialog.hpp"
#include "engine/renderer.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace nolimits {

namespace {

constexpr std::int32_t MINIMUM_MODE_WIDTH = 800;
constexpr std::int32_t MINIMUM_MODE_HEIGHT = 600;

engine::DisplayMode const& display_mode_at(std::uint64_t index) {
    auto const& modes = engine::display_modes();
    ASSERT_VECTOR_INDEX(index, modes.size());
    return modes[index];
}

float display_mode_rate(engine::DisplayMode const& mode) {
    auto const denominator = mode.refresh_rate_denominator;
    if (denominator == 0) {
        return 0;
    }
    if (denominator == 1) {
        return static_cast<float>(mode.refresh_rate_numerator);
    }
    return static_cast<float>(mode.refresh_rate_numerator) / static_cast<float>(denominator);
}

struct DisplayModeIndexLess {
    bool operator()(std::uint64_t left, std::uint64_t right) const {
        auto const& left_mode = display_mode_at(left);
        auto const& right_mode = display_mode_at(right);
        if (left_mode.width != right_mode.width) {
            return static_cast<std::int32_t>(left_mode.width) < static_cast<std::int32_t>(right_mode.width);
        }
        if (left_mode.height != right_mode.height) {
            return static_cast<std::int32_t>(left_mode.height) < static_cast<std::int32_t>(right_mode.height);
        }
        if (left_mode.bits_per_pixel != right_mode.bits_per_pixel) {
            return left_mode.bits_per_pixel < right_mode.bits_per_pixel;
        }
        return display_mode_rate(left_mode) < display_mode_rate(right_mode);
    }
};

struct WindowSizeLess {
    bool operator()(engine::gui::Size const& left, engine::gui::Size const& right) const {
        if (left.width < right.width) {
            return true;
        }
        return left.width == right.width && left.height < right.height;
    }
};

bool contains_size(std::vector<engine::gui::Size> const& sizes, engine::DisplayMode const& mode) {
    for (auto const& size : sizes) {
        if (size.width == static_cast<std::int32_t>(mode.width) && size.height == static_cast<std::int32_t>(mode.height)) {
            return true;
        }
    }
    return false;
}

bool contains_equal_mode(std::vector<std::uint64_t> const& indices, engine::DisplayMode const& mode) {
    for (auto const index : indices) {
        auto const& other = display_mode_at(index);
        if (other.width == mode.width && other.height == mode.height && other.bits_per_pixel == mode.bits_per_pixel &&
            other.refresh_rate_numerator == mode.refresh_rate_numerator && other.refresh_rate_denominator == mode.refresh_rate_denominator) {
            return true;
        }
    }
    return false;
}

void erase_index(std::vector<std::uint64_t>& indices, std::size_t position) {
    indices.erase(indices.begin() + static_cast<std::ptrdiff_t>(position));
}

void remove_high_color_modes(std::vector<std::uint64_t>& indices) {
    for (auto remaining = indices.size(); remaining != 0; --remaining) {
        auto const position = remaining - 1;
        if (display_mode_at(indices[position]).bits_per_pixel == 16) {
            erase_index(indices, position);
        }
    }
}

bool has_rated_twin(std::vector<std::uint64_t> const& indices, std::size_t position, engine::DisplayMode const& mode) {
    auto const count = indices.size() > 1 ? indices.size() : 1;
    for (std::size_t other = 0; other < count; ++other) {
        if (other == position) {
            continue;
        }
        auto const& candidate = display_mode_at(indices[other]);
        if (candidate.bits_per_pixel == mode.bits_per_pixel && candidate.width == mode.width && candidate.height == mode.height &&
            candidate.refresh_rate_numerator != 0) {
            return true;
        }
    }
    return false;
}

void remove_unrated_twins(std::vector<std::uint64_t>& indices) {
    for (auto remaining = indices.size(); remaining != 0; --remaining) {
        auto const position = remaining - 1;
        auto const& mode = display_mode_at(indices[position]);
        if (mode.refresh_rate_numerator != 0 || indices.size() == 0) {
            continue;
        }
        if (has_rated_twin(indices, position, mode)) {
            erase_index(indices, position);
        }
    }
}

}

void Main::collect_display_modes() {
    display_mode_indices.clear();
    window_sizes.clear();
    auto* renderer = engine::Renderer::instance();
    auto const desktop = renderer->get_desktop_display_mode();
    auto const current = renderer->get_current_display_mode();
    engine::log_at_level(engine::LogLevel::system)("Desktop Display Mode: %s\n", engine::display_mode_text(desktop).c_str());
    engine::log_at_level(engine::LogLevel::system)("Current Display Mode: %s\n", engine::display_mode_text(current).c_str());
    window_sizes.push_back({.width = static_cast<std::int32_t>(desktop.width), .height = static_cast<std::int32_t>(desktop.height)});
    auto const mode_count = engine::display_modes().size();
    if (mode_count != 0) {
        auto true_color_found = false;
        auto const count = mode_count > 1 ? mode_count : 1;
        for (std::uint64_t index = 0; index < count; ++index) {
            auto const& mode = display_mode_at(index);
            auto const width = static_cast<std::int32_t>(mode.width);
            auto const height = static_cast<std::int32_t>(mode.height);
            if (width < MINIMUM_MODE_WIDTH || height < MINIMUM_MODE_HEIGHT) {
                continue;
            }
            if (width <= static_cast<std::int32_t>(desktop.width) && height <= static_cast<std::int32_t>(desktop.height) && !contains_size(window_sizes, mode)) {
                window_sizes.push_back({.width = width, .height = height});
            }
            auto const bits = mode.bits_per_pixel;
            if (bits != 32 && bits != 16) {
                continue;
            }
            auto const true_color = bits == 32;
            if (!true_color && true_color_found) {
                continue;
            }
            true_color_found = true_color || true_color_found;
            if (!contains_equal_mode(display_mode_indices, mode)) {
                display_mode_indices.push_back(index);
            }
        }
        if (true_color_found && display_mode_indices.size() != 0) {
            remove_high_color_modes(display_mode_indices);
        }
    }
    remove_unrated_twins(display_mode_indices);
    std::sort(display_mode_indices.begin(), display_mode_indices.end(), DisplayModeIndexLess{});
    std::sort(window_sizes.begin(), window_sizes.end(), WindowSizeLess{});
}

}
