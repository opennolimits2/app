#include "engine/collada/animation_channel.hpp"

#include "engine/collada/animation_conversion.hpp"
#include "engine/collada/matrix_animation_channel.hpp"
#include "engine/collada/matrix_component_animation_channel.hpp"
#include "engine/collada/matrix_transform.hpp"
#include "engine/collada/rotate_transform.hpp"
#include "engine/collada/rotation_animation_channel.hpp"
#include "engine/collada/scale_animation_channel.hpp"
#include "engine/collada/scale_transform.hpp"
#include "engine/collada/scale_xyz_animation_channel.hpp"
#include "engine/collada/scene_conversion.hpp"
#include "engine/collada/translate_transform.hpp"
#include "engine/collada/translation_animation_channel.hpp"
#include "engine/collada/translation_xyz_animation_channel.hpp"
#include "engine/log_function.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

namespace engine::collada {

namespace {
constexpr std::size_t MATRIX_ROW_STRIDE = 4;
constexpr std::uint32_t MATRIX_INDEX_LIMIT = 3;
constexpr std::uint32_t TRANSLATION_COMPONENT_LIMIT = 2;
constexpr std::uint32_t ROTATION_COMPONENT_LIMIT = 3;
constexpr std::uint32_t SCALE_COMPONENT_LIMIT = 2;

struct TimeSample {
    std::size_t index;
    double fraction;
    bool blended;
};

std::optional<TimeSample> sample_times(std::vector<double> const& times, double time) {
    auto const count = times.size();
    if (count == 0) {
        return std::nullopt;
    }
    auto const position = static_cast<std::size_t>(std::upper_bound(times.begin(), times.end(), time) - times.begin());
    if (position == count) {
        return TimeSample{.index = count - 1, .fraction = 0, .blended = false};
    }
    if (position == 0) {
        return TimeSample{.index = 0, .fraction = 0, .blended = false};
    }
    auto const previous_time = times[position - 1];
    auto const step = times[position] - previous_time;
    if (step < 0x1p-22 || std::isnan(step)) {
        return TimeSample{.index = position - 1, .fraction = 0, .blended = false};
    }
    auto const fraction = (time - previous_time) / step;
    if (fraction == 0.0) {
        return TimeSample{.index = position - 1, .fraction = 0, .blended = false};
    }
    return TimeSample{.index = position, .fraction = fraction, .blended = true};
}

double blend_values(std::vector<double> const& values, TimeSample const& sample) {
    if (!sample.blended) {
        return values[sample.index];
    }
    auto const lower = values[sample.index - 1];
    auto const upper = values[sample.index];
    return lower * (1.0 - sample.fraction) + sample.fraction * upper;
}

double blend_offset_values(std::vector<double> const& values, TimeSample const& sample) {
    if (!sample.blended) {
        return values[sample.index];
    }
    auto const lower = values[sample.index - 1];
    auto const upper = values[sample.index];
    return sample.fraction * (upper - lower) + lower;
}
}

void MatrixAnimationChannel::apply(Transform* transform, double time) const {
    auto* const target = transform->as_matrix_transform();
    if (target == nullptr) {
        log_leveled(LogLevel::warning, "%s\n", "DAE matrix transform not matching");
        return;
    }
    auto const sample = sample_times(times, time);
    if (!sample) {
        return;
    }
    if (!sample->blended) {
        target->values = std::bit_cast<std::array<double, 16>>(values[sample->index]);
        return;
    }
    auto const lower = std::bit_cast<std::array<double, 16>>(values[sample->index - 1]);
    auto const upper = std::bit_cast<std::array<double, 16>>(values[sample->index]);
    auto const complement = 1.0 - sample->fraction;
    for (std::size_t element = 0; element < target->values.size(); ++element) {
        target->values[element] = lower[element] * complement + sample->fraction * upper[element];
    }
}

void MatrixComponentAnimationChannel::apply(Transform* transform, double time) const {
    auto* const target = transform->as_matrix_transform();
    if (target == nullptr || static_cast<std::uint32_t>(row) > MATRIX_INDEX_LIMIT || static_cast<std::uint32_t>(column) > MATRIX_INDEX_LIMIT) {
        log_leveled(LogLevel::warning, "%s\n", "DAE matrix transform not matching");
        return;
    }
    auto const sample = sample_times(times, time);
    if (!sample) {
        return;
    }
    target->values[static_cast<std::size_t>(row) * MATRIX_ROW_STRIDE + static_cast<std::size_t>(column)] = blend_values(values, *sample);
}

void TranslationXYZAnimationChannel::apply(Transform* transform, double time) const {
    auto* const target = transform->as_translate_transform();
    if (target == nullptr) {
        log_leveled(LogLevel::warning, "%s\n", "DAE matrix transform not matching");
        return;
    }
    auto const sample = sample_times(times, time);
    if (!sample) {
        return;
    }
    target->values[0] = blend_offset_values(x, *sample);
    target->values[1] = blend_offset_values(y, *sample);
    target->values[2] = blend_offset_values(z, *sample);
}

void ScaleXYZAnimationChannel::apply(Transform* transform, double time) const {
    auto* const target = transform->as_scale_transform();
    if (target == nullptr) {
        log_leveled(LogLevel::warning, "%s\n", "DAE scale transform not matching");
        return;
    }
    auto const sample = sample_times(times, time);
    if (!sample) {
        return;
    }
    target->values[0] = blend_values(x, *sample);
    target->values[1] = blend_values(y, *sample);
    target->values[2] = blend_values(z, *sample);
}

void TranslationAnimationChannel::apply(Transform* transform, double time) const {
    auto* const target = transform->as_translate_transform();
    if (target == nullptr || static_cast<std::uint32_t>(component) > TRANSLATION_COMPONENT_LIMIT) {
        log_leveled(LogLevel::warning, "%s\n", "DAE matrix transform not matching");
        return;
    }
    auto const sample = sample_times(times, time);
    if (!sample) {
        return;
    }
    target->values[static_cast<std::size_t>(component)] = blend_values(values, *sample);
}

void RotationAnimationChannel::apply(Transform* transform, double time) const {
    auto* const target = transform->as_rotate_transform();
    if (target == nullptr || static_cast<std::uint32_t>(component) > ROTATION_COMPONENT_LIMIT) {
        log_leveled(LogLevel::warning, "%s\n", "DAE matrix transform not matching");
        return;
    }
    auto const sample = sample_times(times, time);
    if (!sample) {
        return;
    }
    target->values[static_cast<std::size_t>(component)] = blend_values(values, *sample);
}

void ScaleAnimationChannel::apply(Transform* transform, double time) const {
    auto* const target = transform->as_scale_transform();
    if (target == nullptr || static_cast<std::uint32_t>(component) > SCALE_COMPONENT_LIMIT) {
        log_leveled(LogLevel::warning, "%s\n", "DAE matrix transform not matching");
        return;
    }
    auto const sample = sample_times(times, time);
    if (!sample) {
        return;
    }
    target->values[static_cast<std::size_t>(component)] = blend_values(values, *sample);
}

bool read_source_times(Source const* source, std::vector<double>& times) {
    std::string parameter_name;
    if (!source->read_column(0, times, parameter_name)) {
        return false;
    }
    return parameter_name.size() == 4 && std::memcmp(parameter_name.data(), "TIME", 4) == 0;
}

}
