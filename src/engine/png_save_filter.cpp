#include "engine/png.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

namespace engine::PNG {
namespace {
constexpr std::int32_t FILTER_COUNT = 5;
constexpr std::int32_t CHANNEL_COUNT = 4;
constexpr std::int32_t HISTOGRAM_SIZE = 256;
constexpr std::int32_t UNSET_FILTER = 5;

using Histogram = std::array<std::int32_t, HISTOGRAM_SIZE>;
using ChannelHistograms = std::array<Histogram, FILTER_COUNT>;
using ChannelSums = std::array<double, FILTER_COUNT>;

struct FilterChoiceState {
    std::array<ChannelHistograms, CHANNEL_COUNT> histograms = {};
    std::array<ChannelSums, CHANNEL_COUNT> sums = {};
};

std::int64_t scanline_offset(std::int32_t width, std::int32_t rows) {
    auto const bytes = static_cast<std::uint32_t>(width) * static_cast<std::uint32_t>(rows) * 4;
    return static_cast<std::int64_t>(static_cast<std::int32_t>(bytes));
}

std::int32_t signed_byte(std::int32_t value) {
    return static_cast<std::int8_t>(value);
}

std::int32_t paeth_predictor(std::int32_t left, std::int32_t up, std::int32_t upper_left) {
    auto const estimate = up + left - upper_left;
    auto const distance_left = std::abs(estimate - left);
    auto const distance_up = std::abs(estimate - up);
    auto const distance_upper_left = std::abs(estimate - upper_left);
    auto const nearer_vertical = distance_up > distance_upper_left ? upper_left : up;
    auto const use_vertical = distance_left <= distance_upper_left ? distance_left > distance_up : true;
    return use_vertical ? nearer_vertical : left;
}

double histogram_score(Histogram const& histogram) {
    auto score = 0.0;
    for (auto const count : histogram) {
        auto const value = static_cast<double>(count);
        score += count == 0 ? -0.0 : value * value;
    }
    return score;
}

void count_histograms(ChannelHistograms& histograms, std::int32_t current, std::int32_t left_difference, std::int32_t up_difference,
                      std::int32_t average_difference, std::int32_t paeth_difference) {
    ++histograms[0][static_cast<std::uint32_t>(current)];
    ++histograms[1][static_cast<std::uint8_t>(left_difference)];
    ++histograms[2][static_cast<std::uint8_t>(up_difference)];
    ++histograms[3][static_cast<std::uint8_t>(average_difference)];
    ++histograms[4][static_cast<std::uint8_t>(paeth_difference)];
}

void add_first_pixel(FilterChoiceState& choice, std::int32_t active, bool minimum_sum_heuristic, std::int32_t current, std::int32_t up) {
    auto& sums = choice.sums[active];
    auto up_difference = current - up;
    auto average_difference = current - static_cast<std::int32_t>(static_cast<std::uint32_t>(up) >> 1);
    if (minimum_sum_heuristic) {
        auto const magnitude = static_cast<double>(std::abs(signed_byte(current)));
        sums[0] += magnitude;
        sums[1] += magnitude;
        up_difference = signed_byte(up_difference);
        sums[2] += static_cast<double>(std::abs(up_difference));
        average_difference = signed_byte(average_difference);
    } else {
        count_histograms(choice.histograms[active], current, current, up_difference, average_difference, up_difference);
        auto const raw = static_cast<double>(static_cast<std::uint32_t>(current));
        sums[0] += raw;
        sums[1] += raw;
        sums[2] += static_cast<double>(std::abs(up_difference));
    }
    sums[3] += static_cast<double>(std::abs(average_difference));
    sums[4] += static_cast<double>(std::abs(up_difference));
}

void add_pixel(FilterChoiceState& choice, std::int32_t active, bool minimum_sum_heuristic, std::int32_t current, std::int32_t left, std::int32_t up,
               std::int32_t upper_left) {
    auto& sums = choice.sums[active];
    auto const left_difference = current - left;
    auto const up_difference = current - up;
    auto const average_difference = current - static_cast<std::int32_t>(static_cast<std::uint32_t>(up + left) >> 1);
    auto const paeth_difference = current - paeth_predictor(left, up, upper_left);
    if (minimum_sum_heuristic) {
        sums[0] += static_cast<double>(static_cast<std::uint32_t>(std::abs(signed_byte(current))) & 0xff);
        sums[1] += static_cast<double>(std::abs(signed_byte(left_difference)));
        sums[2] += static_cast<double>(std::abs(signed_byte(up_difference)));
        sums[3] += static_cast<double>(std::abs(signed_byte(average_difference)));
        sums[4] += static_cast<double>(std::abs(signed_byte(paeth_difference)));
        return;
    }
    count_histograms(choice.histograms[active], current, left_difference, up_difference, average_difference, paeth_difference);
    sums[0] += static_cast<double>(static_cast<std::uint32_t>(current));
    sums[1] += static_cast<double>(std::abs(left_difference));
    sums[2] += static_cast<double>(std::abs(up_difference));
    sums[3] += static_cast<double>(std::abs(average_difference));
    sums[4] += static_cast<double>(std::abs(paeth_difference));
}

FilterType choose_by_minimum_sum(FilterChoiceState const& choice, std::int32_t active) {
    std::array<double, FILTER_COUNT> totals = {};
    for (std::int32_t filter = 0; filter < FILTER_COUNT; ++filter) {
        auto total = 0.0;
        for (std::int32_t index = 0; index < active; ++index) {
            total += choice.sums[index][filter];
        }
        totals[filter] = total;
    }
    auto smallest = totals[0];
    auto result = totals[1] < totals[0] ? FilterType::sub : FilterType::none;
    smallest = totals[1] < smallest ? totals[1] : smallest;
    if (totals[2] < smallest) {
        smallest = totals[2];
        result = FilterType::up;
    }
    if (totals[3] < smallest) {
        smallest = totals[3];
        result = FilterType::average;
    }
    if (totals[4] < smallest) {
        result = FilterType::paeth;
    }
    return result;
}

std::int32_t choose_by_histogram(FilterChoiceState const& choice, std::int32_t active, PngFilterMode mode) {
    std::array<std::int32_t, CHANNEL_COUNT> best_filters = {UNSET_FILTER, UNSET_FILTER, UNSET_FILTER, UNSET_FILTER};
    std::array<double, CHANNEL_COUNT> best_scores = {};
    std::array<double, FILTER_COUNT> totals = {};
    for (std::int32_t index = 0; index < active; ++index) {
        auto const last_filter = mode == PngFilterMode::adaptive_first_row ? 1 : FILTER_COUNT - 1;
        for (std::int32_t filter = 0; filter <= last_filter; ++filter) {
            auto const score = histogram_score(choice.histograms[index][filter]);
            auto const best = best_filters[index];
            if (best == UNSET_FILTER || score > best_scores[index]) {
                best_filters[index] = filter;
                best_scores[index] = score;
            } else if (score == best_scores[index]) {
                if (choice.sums[index][filter] < choice.sums[index][best]) {
                    best_filters[index] = filter;
                }
            }
            totals[filter] = score + totals[filter];
        }
    }
    auto const first = best_filters[0];
    for (std::int32_t index = 1; index < active; ++index) {
        if (best_filters[index] != first) {
            auto result = totals[1] > totals[0] ? 1 : 0;
            if (mode == PngFilterMode::adaptive_first_row) {
                return result;
            }
            auto largest = totals[1] > totals[0] ? totals[1] : totals[0];
            result = totals[2] > largest ? 2 : result;
            largest = totals[2] > largest ? totals[2] : largest;
            result = totals[3] > largest ? 3 : result;
            largest = totals[3] > largest ? totals[3] : largest;
            if (totals[4] > largest) {
                return 4;
            }
            return result;
        }
    }
    return first;
}
}

FilterType choose_row_filter(SaveOptions const* options, std::int32_t row, std::uint32_t channel_mask, PngFilterMode mode, std::uint8_t const* pixels,
                               std::int32_t width, std::int32_t height) {
    if (mode == PngFilterMode::none) {
        return FilterType::none;
    }
    if (mode == PngFilterMode::sub) {
        return FilterType::sub;
    }
    FilterChoiceState choice;
    auto const row_bytes = static_cast<std::int64_t>(width) * 4;
    auto const current_rows = static_cast<std::int32_t>(~static_cast<std::uint32_t>(row) + static_cast<std::uint32_t>(height));
    auto const upper_rows = static_cast<std::int32_t>(static_cast<std::uint32_t>(height) - static_cast<std::uint32_t>(row));
    auto const* current_row = pixels + row_bytes * static_cast<std::int64_t>(current_rows);
    auto const* upper_row = row > 0 ? pixels + static_cast<std::int64_t>(upper_rows) * row_bytes : nullptr;
    std::int32_t active = 0;
    for (std::uint32_t channel = 0; channel < CHANNEL_COUNT; ++channel) {
        if (((channel_mask >> channel) & 1) == 0) {
            continue;
        }
        if (width >= 1) {
            auto const up = row >= 1 ? upper_row[channel] : 0;
            auto const minimum_sum_heuristic = options->minimum_sum_heuristic;
            add_first_pixel(choice, active, minimum_sum_heuristic, current_row[channel], up);
            for (std::int32_t x = 1; x < width; ++x) {
                auto const offset = static_cast<std::size_t>(x) * 4 + channel;
                auto const upper = row >= 1 ? upper_row[offset] : 0;
                auto const upper_left = row >= 1 ? upper_row[offset - 4] : 0;
                add_pixel(choice, active, minimum_sum_heuristic, current_row[offset], current_row[offset - 4], upper, upper_left);
            }
        }
        ++active;
    }
    if (active == 0) {
        return FilterType::none;
    }
    if (options->minimum_sum_heuristic) {
        return choose_by_minimum_sum(choice, active);
    }
    return static_cast<FilterType>(choose_by_histogram(choice, active, mode));
}

void filter_row(SaveOptions const* options, std::uint8_t* output, std::uint32_t channel_mask, PngFilterMode mode, std::uint8_t const* pixels,
                std::int32_t width, std::int32_t height, std::int32_t row) {
    auto const channels = static_cast<std::int32_t>(std::popcount(channel_mask & 0xf));
    auto choice_mode = mode;
    if (row == 0) {
        choice_mode = mode == PngFilterMode::adaptive ? PngFilterMode::adaptive_first_row : mode;
    }
    auto type = choose_row_filter(options, row, channel_mask, choice_mode, pixels, width, height);
    if (type == FilterType::up && row == 0) {
        type = FilterType::none;
    }
    auto const* current_row =
        pixels + scanline_offset(width, static_cast<std::int32_t>(~static_cast<std::uint32_t>(row) + static_cast<std::uint32_t>(height)));
    auto const* upper_row = pixels + scanline_offset(width, static_cast<std::int32_t>(static_cast<std::uint32_t>(height) - static_cast<std::uint32_t>(row)));
    auto selected = [channel_mask](std::uint32_t channel) {
        return ((channel_mask >> channel) & 1) != 0;
    };
    auto* written = output + 1;
    switch (type) {
    case FilterType::sub: {
        output[0] = static_cast<std::uint8_t>(FilterType::sub);
        for (std::uint32_t channel = 0; channel < CHANNEL_COUNT; ++channel) {
            if (selected(channel)) {
                *written++ = current_row[channel];
            }
        }
        auto const remaining = static_cast<std::int64_t>(channels) * (static_cast<std::int64_t>(width) - 1);
        if (static_cast<std::uint32_t>(remaining) == 0) {
            return;
        }
        auto* const end = written + remaining;
        for (std::size_t x = 1; written != end; ++x) {
            for (std::uint32_t channel = 0; channel < CHANNEL_COUNT; ++channel) {
                if (selected(channel)) {
                    *written++ = static_cast<std::uint8_t>(current_row[x * 4 + channel] - current_row[x * 4 - 4 + channel]);
                }
            }
        }
        return;
    }
    case FilterType::up: {
        output[0] = static_cast<std::uint8_t>(FilterType::up);
        auto const total = static_cast<std::int64_t>(channels) * static_cast<std::int64_t>(width);
        if (static_cast<std::uint32_t>(total) == 0) {
            return;
        }
        auto* const end = written + total;
        for (std::size_t x = 0; written != end; ++x) {
            for (std::uint32_t channel = 0; channel < CHANNEL_COUNT; ++channel) {
                if (selected(channel)) {
                    *written++ = static_cast<std::uint8_t>(current_row[x * 4 + channel] - upper_row[x * 4 + channel]);
                }
            }
        }
        return;
    }
    case FilterType::average: {
        output[0] = static_cast<std::uint8_t>(FilterType::average);
        auto const* above = row > 0 ? upper_row : nullptr;
        if (width < 1) {
            return;
        }
        std::array<std::uint32_t, CHANNEL_COUNT> left = {};
        for (std::size_t x = 0; x < static_cast<std::size_t>(width); ++x) {
            std::array<std::uint32_t, CHANNEL_COUNT> up = {};
            if (row >= 1) {
                for (std::uint32_t channel = 0; channel < CHANNEL_COUNT; ++channel) {
                    up[channel] = above[x * 4 + channel];
                }
            }
            std::array<std::uint32_t, CHANNEL_COUNT> current = {};
            for (std::uint32_t channel = 0; channel < CHANNEL_COUNT; ++channel) {
                current[channel] = current_row[x * 4 + channel];
            }
            for (std::uint32_t channel = 0; channel < CHANNEL_COUNT; ++channel) {
                if (selected(channel)) {
                    *written++ = static_cast<std::uint8_t>(current[channel] - ((up[channel] + (left[channel] & 0xff)) >> 1));
                }
            }
            left = current;
        }
        return;
    }
    case FilterType::paeth: {
        output[0] = static_cast<std::uint8_t>(FilterType::paeth);
        auto const* above = row > 0 ? upper_row : nullptr;
        if (width < 1) {
            return;
        }
        std::array<std::int32_t, CHANNEL_COUNT> left = {};
        std::array<std::int32_t, CHANNEL_COUNT> upper_left = {};
        for (std::size_t x = 0; x < static_cast<std::size_t>(width); ++x) {
            std::array<std::int32_t, CHANNEL_COUNT> up = {};
            if (row >= 1) {
                for (std::uint32_t channel = 0; channel < CHANNEL_COUNT; ++channel) {
                    up[channel] = above[x * 4 + channel];
                }
            }
            std::array<std::int32_t, CHANNEL_COUNT> current = {};
            for (std::uint32_t channel = 0; channel < CHANNEL_COUNT; ++channel) {
                current[channel] = current_row[x * 4 + channel];
            }
            for (std::uint32_t channel = 0; channel < CHANNEL_COUNT; ++channel) {
                if (selected(channel)) {
                    *written++ = static_cast<std::uint8_t>(current[channel] - paeth_predictor(left[channel] & 0xff, up[channel], upper_left[channel] & 0xff));
                }
            }
            left = current;
            upper_left = up;
        }
        return;
    }
    default: {
        output[0] = static_cast<std::uint8_t>(FilterType::none);
        auto const total = static_cast<std::int64_t>(channels) * static_cast<std::int64_t>(width);
        if (static_cast<std::uint32_t>(total) == 0) {
            return;
        }
        auto* const end = written + total;
        for (std::size_t x = 0; written != end; ++x) {
            for (std::uint32_t channel = 0; channel < CHANNEL_COUNT; ++channel) {
                if (selected(channel)) {
                    *written++ = current_row[x * 4 + channel];
                }
            }
        }
        return;
    }
    }
}
}
