#include "engine/waveform.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>

namespace engine {
namespace {
constexpr std::uint32_t TABLE_INDEX_MASK = 0x3ff;
constexpr auto LARGEST_SCALE = 4194304.0f;

std::uint32_t table_index(float angle) {
    auto const steps = static_cast<float>(static_cast<double>(angle) * 162.97466172610083);
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(steps)) & TABLE_INDEX_MASK;
}
}

WaveformTableStorage& WaveformTableStorage::instance() {
    static WaveformTableStorage storage;
    return storage;
}

std::array<float const*, 5> const& waveform_tables() {
    auto const& storage = WaveformTableStorage::instance();
    static std::array<float const*, 5> const tables = {
        storage.triangle.data(), storage.square.data(), storage.sawtooth.data(), storage.inverse_sawtooth.data(), storage.cosine.data(),
    };
    return tables;
}

float sine_from_table(float angle) {
    return WaveformTableStorage::instance().sine[table_index(angle)];
}

float cosine_from_table(float angle) {
    return WaveformTableStorage::instance().cosine[table_index(angle)];
}

float evaluate_waveform(std::int32_t type, float base, float amplitude, float phase, float frequency, float time) {
    auto const table_slot = static_cast<std::uint32_t>(type - 1);
    auto const* table = table_slot <= 4 ? waveform_tables()[static_cast<std::int8_t>(table_slot)] : WaveformTableStorage::instance().sine.data();
    auto const position = static_cast<double>(time * frequency + phase);
    auto const fraction = position - std::floor(position);
    auto const index = static_cast<std::uint32_t>(static_cast<std::int32_t>(fraction * 1024.0)) & TABLE_INDEX_MASK;
    return amplitude * table[index] + base;
}

void texture_scale_about_center(float factor, float& scale, float& offset) {
    auto const fallback = factor < 0 ? -LARGEST_SCALE : LARGEST_SCALE;
    auto const reciprocal = 1 / factor;
    auto const result = std::fabs(factor) < 0x1p-22f ? fallback : reciprocal;
    auto const centered = static_cast<float>(static_cast<double>(result) * -0.5 + 0.5);
    scale = result;
    offset = centered;
}

void texture_rotation_about_center(std::span<Vector4<float>, 2> rows, float speed, float time) {
    auto const angle = std::fmod(static_cast<double>(speed) * static_cast<double>(time), 2.0 * std::numbers::pi);
    auto const sine = static_cast<float>(std::sin(angle));
    auto const cosine = static_cast<float>(std::cos(angle));
    rows[0].x = cosine;
    rows[0].y = -sine;
    rows[0].z = 0;
    rows[0].w = sine * 0.5f + (cosine * -0.5f + 0.5f);
    rows[1].x = sine;
    rows[1].y = cosine;
    rows[1].z = 0;
    rows[1].w = cosine * -0.5f + (sine * -0.5f + 0.5f);
}
}

namespace engine {
void initialize_waveform_tables() {
    auto& storage = WaveformTableStorage::instance();
    if (storage.initialized) {
        return;
    }
    storage.initialized = true;
    for (std::size_t index = 0; index < storage.sine.size(); ++index) {
        auto const signed_index = static_cast<std::int32_t>(index);
        auto const fraction = static_cast<double>(signed_index) * 0x1p-10;
        auto const angle = fraction * 6.283185307179586;
        storage.sine[index] = static_cast<float>(std::sin(angle));
        storage.cosine[index] = static_cast<float>(std::cos(angle));
        storage.square[index] = index < 512 ? 1.0f : -1.0f;
        auto const ramp = static_cast<float>(fraction);
        storage.sawtooth[index] = ramp;
        storage.inverse_sawtooth[index] = 1 - ramp;
        if (index > 511) {
            storage.triangle[index] = -storage.triangle[index - 512];
        } else if (index > 255) {
            storage.triangle[index] = 1 - storage.triangle[index - 256];
        } else {
            storage.triangle[index] = static_cast<float>(signed_index) * 0.00390625f;
        }
    }
}
}
