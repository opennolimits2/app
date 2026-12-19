#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/texture_creation.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace engine {
namespace {
enum class FixZeroAlphaState : std::uint8_t {
    unknown = 0,
    opaque = 1,
    zero = 2,
    first_wave = 3,
    second_wave = 4,
};

struct PixelCoordinate {
    std::uint32_t index = 0;
    std::int32_t x = 0;
    std::int32_t y = 0;
};

struct FixZeroAlphaImage {
    std::vector<Vector3<float>> linear_colors;
    std::uint32_t* pixels = nullptr;
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::int32_t pitch = 0;
    bool with_linear = false;
};

constexpr std::size_t MAXIMUM_NEIGHBORS = 8;
constexpr float EDGE_WEIGHT = 2.0f;
constexpr float CORNER_WEIGHT = 1.0f;

using States = std::vector<FixZeroAlphaState>;
using Coordinates = std::vector<PixelCoordinate>;

std::uint32_t* pixel_at(std::uint32_t* pixels, std::int32_t pitch, std::uint32_t width, std::uint32_t index) {
    auto const row = index / width;
    auto const column = index - row * width;
    auto* const line = pixels + static_cast<std::int64_t>(static_cast<std::int32_t>(row)) * pitch;
    return line + static_cast<std::int32_t>(column);
}

std::uint8_t alpha_at(std::uint32_t* pixels, std::int32_t pitch, std::uint32_t width, std::uint32_t index) {
    return PackedColor{.channels = *pixel_at(pixels, pitch, width, index)}.alpha();
}

struct ZeroNeighbors {
    std::array<PixelCoordinate, MAXIMUM_NEIGHBORS> coordinates;
    std::size_t count = 0;

    void add_if_zero(States const& states, std::uint32_t index, std::int32_t x, std::int32_t y) {
        if (states[index] != FixZeroAlphaState::zero) {
            return;
        }
        coordinates[count] = PixelCoordinate{.index = index, .x = x, .y = y};
        count = count + 1;
    }
};

struct SourceNeighbors {
    std::array<float, MAXIMUM_NEIGHBORS> weights;
    std::array<Vector3<float>, MAXIMUM_NEIGHBORS> colors;
    std::size_t count = 0;

    void add_if_source(States const& states, FixZeroAlphaImage const& image, FixZeroAlphaState source_state, std::uint32_t index, float weight) {
        if (states[index] != source_state) {
            return;
        }
        weights[count] = weight;
        colors[count] = image.linear_colors[index];
        count = count + 1;
    }
};

std::uint32_t row_start(std::int32_t width, std::int32_t row) {
    return static_cast<std::uint32_t>(width) * static_cast<std::uint32_t>(row);
}

std::uint32_t offset(std::uint32_t start, std::int32_t column) {
    return start + static_cast<std::uint32_t>(column);
}

ZeroNeighbors zero_neighbors(States const& states, FixZeroAlphaImage const& image, PixelCoordinate const& coordinate) {
    ZeroNeighbors neighbors;
    auto const x = coordinate.x;
    auto const y = coordinate.y;
    if (y - 1 >= 0) {
        auto const row = row_start(image.width, y - 1);
        neighbors.add_if_zero(states, offset(row, x), x, y - 1);
        if (x - 1 >= 0) {
            neighbors.add_if_zero(states, offset(row, x - 1), x - 1, y - 1);
        }
        if (x + 1 < image.width) {
            neighbors.add_if_zero(states, offset(row, x + 1), x + 1, y - 1);
        }
    }
    if (y + 1 < image.height) {
        auto const row = row_start(image.width, y + 1);
        neighbors.add_if_zero(states, offset(row, x), x, y + 1);
        if (x - 1 >= 0) {
            neighbors.add_if_zero(states, offset(row, x - 1), x - 1, y + 1);
        }
        if (x + 1 < image.width) {
            neighbors.add_if_zero(states, offset(row, x + 1), x + 1, y + 1);
        }
    }
    if (x + 1 < image.width) {
        neighbors.add_if_zero(states, offset(row_start(image.width, y), x + 1), x + 1, y);
    }
    if (x - 1 >= 0) {
        neighbors.add_if_zero(states, offset(row_start(image.width, y), x - 1), x - 1, y);
    }
    return neighbors;
}

SourceNeighbors source_neighbors(States const& states, FixZeroAlphaImage const& image, FixZeroAlphaState source_state, PixelCoordinate const& coordinate) {
    SourceNeighbors neighbors;
    auto const x = coordinate.x;
    auto const y = coordinate.y;
    auto const width = image.width;
    if (y > 0) {
        auto const row = row_start(width, y - 1);
        neighbors.add_if_source(states, image, source_state, offset(row, x), EDGE_WEIGHT);
        if (x >= 1) {
            neighbors.add_if_source(states, image, source_state, offset(row, x) - 1, CORNER_WEIGHT);
        }
        if (x + 1 < width) {
            neighbors.add_if_source(states, image, source_state, offset(row, x + 1), CORNER_WEIGHT);
        }
    }
    if (y + 1 < image.height) {
        auto const row = row_start(width, y + 1);
        neighbors.add_if_source(states, image, source_state, offset(row, x), EDGE_WEIGHT);
        if (x >= 1) {
            neighbors.add_if_source(states, image, source_state, offset(row, x) - 1, CORNER_WEIGHT);
        }
        if (x + 1 < width) {
            neighbors.add_if_source(states, image, source_state, offset(row, x + 1), CORNER_WEIGHT);
        }
    }
    if (x + 1 < width) {
        neighbors.add_if_source(states, image, source_state, offset(row_start(width, y), x + 1), EDGE_WEIGHT);
    }
    if (x >= 1) {
        neighbors.add_if_source(states, image, source_state, offset(row_start(width, y), x) - 1, EDGE_WEIGHT);
    }
    return neighbors;
}

Vector3<float> averaged_color(SourceNeighbors const& neighbors) {
    if (neighbors.count == 1) {
        return neighbors.colors[0];
    }
    auto red = 0.0f;
    auto green = 0.0f;
    auto blue = 0.0f;
    auto weight_sum = 0.0f;
    for (std::size_t index = 0; index < neighbors.count; ++index) {
        auto const& color = neighbors.colors[index];
        auto const weight = neighbors.weights[index];
        auto const weighted_red = weight * color.x;
        auto const weighted_green = weight * color.y;
        auto const weighted_blue = weight * color.z;
        red = red + weighted_red;
        green = green + weighted_green;
        blue = blue + weighted_blue;
        weight_sum = weight_sum + weight;
    }
    auto const inverse = 1.0f / weight_sum;
    return {.x = inverse * red, .y = inverse * green, .z = inverse * blue};
}

void fix_candidate(States& states, FixZeroAlphaImage& image, FixZeroAlphaState source_state, FixZeroAlphaState target_state,
                   PixelCoordinate const& candidate, Coordinates& next) {
    ASSERT(states[candidate.index] == FixZeroAlphaState::zero);
    ASSERT(image.with_linear);
    auto const sources = source_neighbors(states, image, source_state, candidate);
    ASSERT(sources.count != 0);
    image.linear_colors[candidate.index] = averaged_color(sources);
    states[candidate.index] = target_state;
    next.push_back(candidate);
}

bool fix_zero_alpha_wave(Coordinates const& front, Coordinates& next, States& states, FixZeroAlphaImage& image, FixZeroAlphaState source_state,
                         FixZeroAlphaState target_state) {
    next.clear();
    auto fixed = false;
    for (auto const& coordinate : front) {
        auto const candidates = zero_neighbors(states, image, coordinate);
        if (candidates.count == 0) {
            continue;
        }
        for (std::size_t index = 0; index < candidates.count; ++index) {
            fix_candidate(states, image, source_state, target_state, candidates.coordinates[index], next);
        }
        fixed = true;
    }
    return fixed;
}
}

void fix_zero_alpha(bool alpha_tested, bool linear, BitmapSize const* size, std::int32_t pitch, std::uint32_t* pixels) {
    auto const width = static_cast<std::uint32_t>(size->width);
    auto const height = static_cast<std::uint32_t>(size->height);
    FixZeroAlphaImage image{.pixels = pixels, .width = size->width, .height = size->height, .pitch = pitch};
    auto const threshold = alpha_tested ? 0x7f : std::uint8_t{0};
    auto const count = height * width;
    if (count == 0) {
        return;
    }
    std::size_t opaque = 0;
    std::size_t transparent = 0;
    for (std::uint32_t index = 0; index != count; ++index) {
        if (threshold < alpha_at(pixels, pitch, width, index)) {
            opaque = opaque + 1;
        } else {
            transparent = transparent + 1;
        }
    }
    if (transparent == 0 || opaque == 0) {
        return;
    }
    States states(count);
    Coordinates front;
    front.reserve(opaque);
    Coordinates next;
    next.reserve(transparent);
    if (size->height >= 1 && size->width >= 1) {
        for (std::uint64_t row = 0; row != height; ++row) {
            for (std::uint64_t column = 0; column != width; ++column) {
                auto const index = static_cast<std::uint32_t>(column + row * width);
                if (threshold >= alpha_at(pixels, pitch, width, index)) {
                    states[index] = FixZeroAlphaState::zero;
                    continue;
                }
                states[index] = FixZeroAlphaState::opaque;
                front.push_back(PixelCoordinate{.index = index, .x = static_cast<std::int32_t>(column), .y = static_cast<std::int32_t>(row)});
            }
        }
    }
    image.linear_colors.clear();
    image.linear_colors.resize(count, Vector3<float>{});
    for (std::uint32_t index = 0; index != count; ++index) {
        if (states[index] != FixZeroAlphaState::opaque) {
            continue;
        }
        PackedColor const color{.channels = *pixel_at(pixels, pitch, width, index)};
        if (linear) {
            color.rgb_fractions(image.linear_colors[index]);
        } else {
            color.linear_rgb_fractions(image.linear_colors[index]);
        }
    }
    image.with_linear = true;
    if (fix_zero_alpha_wave(front, next, states, image, FixZeroAlphaState::opaque, FixZeroAlphaState::first_wave)) {
        auto source_state = FixZeroAlphaState::first_wave;
        auto target_state = FixZeroAlphaState::second_wave;
        auto fixed = true;
        while (fixed) {
            std::swap(front, next);
            fixed = fix_zero_alpha_wave(front, next, states, image, source_state, target_state);
            std::swap(source_state, target_state);
        }
    }
    ASSERT(image.with_linear);
    ASSERT(count == image.linear_colors.size());
    ASSERT(count == states.size());
    for (std::uint32_t index = 0; index != count; ++index) {
        if (states[index] == FixZeroAlphaState::opaque) {
            continue;
        }
        auto* const pixel = pixel_at(pixels, pitch, width, index);
        auto const alpha = PackedColor{.channels = *pixel}.alpha();
        PackedColor color;
        if (linear) {
            color.set_from_rgb(image.linear_colors[index]);
        } else {
            color.set_from_linear_rgb(image.linear_colors[index]);
        }
        color.set_alpha(alpha);
        *pixel = color.channels;
    }
}
}
