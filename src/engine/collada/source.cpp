#include "engine/collada/document.hpp"

#include "engine/collada/animation_conversion.hpp"
#include "engine/collada/export_identifiers.hpp"
#include "engine/collada/scene_conversion.hpp"
#include "engine/color.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/program_environment.hpp"
#include "engine/scalar_math.hpp"
#include "engine/string_tools.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace engine::collada {
namespace {
constexpr std::size_t MATRIX_VALUE_COUNT = 16;
}

bool Source::read_column(std::uint64_t column, std::vector<double>& values, std::string& parameter_name) const {
    values.clear();
    parameter_name.clear();
    auto const* const float_array = this->float_array.get();
    if (float_array == nullptr) {
        return false;
    }
    if (!technique_common) {
        return false;
    }
    auto const* const accessor = technique_common->accessor.get();
    if (accessor == nullptr) {
        return false;
    }
    if (accessor->source.size() <= 1) {
        return false;
    }
    if (!(float_array->id == accessor->source.c_str() + 1)) {
        return false;
    }
    std::uint64_t const count = accessor->count;
    std::uint64_t const stride = accessor->stride;
    if (stride * count > float_array->values.size()) {
        return false;
    }
    if (column >= accessor->params.size()) {
        return false;
    }
    auto const& parameter = *accessor->params[column];
    if (!string_equals(parameter.type, "float") && !string_equals(parameter.type, "double")) {
        return false;
    }
    parameter_name = parameter.name;
    values.reserve(count);
    for (std::uint64_t index = 0; index != count; ++index) {
        auto const position = index * stride + column;
        double value = 0;
        if (position < float_array->values.size()) {
            value = float_array->values[position];
        }
        values.push_back(value);
    }
    return true;
}

bool Source::read_matrices(std::vector<Matrix4x4<double>>& matrices) const {
    matrices.clear();
    auto const* const float_array = this->float_array.get();
    if (float_array == nullptr) {
        return false;
    }
    if (!technique_common) {
        return false;
    }
    auto const* const accessor = technique_common->accessor.get();
    if (accessor == nullptr) {
        return false;
    }
    if (accessor->source.size() <= 1) {
        return false;
    }
    if (!(float_array->id == accessor->source.c_str() + 1)) {
        return false;
    }
    std::uint64_t const count = accessor->count;
    std::uint64_t const stride = accessor->stride;
    if (!(stride * count <= float_array->values.size()) || stride < MATRIX_VALUE_COUNT) {
        return false;
    }
    if (accessor->params.empty()) {
        return false;
    }
    std::uint64_t matrix_parameter = ~std::uint64_t{0};
    for (std::uint64_t index = 0; index != accessor->params.size(); ++index) {
        auto const& type = accessor->params[index]->type;
        if (type.size() == 8 && std::memcmp(type.data(), "float4x4", 8) == 0) {
            matrix_parameter = index;
        }
    }
    if (matrix_parameter == ~std::uint64_t{0}) {
        return false;
    }
    matrices.reserve(count);
    for (std::uint64_t index = 0; index != count; ++index) {
        auto const position = index * stride + matrix_parameter;
        auto const available = float_array->values.size();
        if (position >= available || position + 15 >= available) {
            continue;
        }
        auto const* const row_major = float_array->values.data() + position;
        std::array<double, MATRIX_VALUE_COUNT> transposed;
        for (std::size_t row = 0; row != 4; ++row) {
            for (std::size_t column = 0; column != 4; ++column) {
                transposed[column * 4 + row] = row_major[row * 4 + column];
            }
        }
        matrices.push_back(matrix4x4_from_column_major(transposed.data()));
    }
    return true;
}

FloatArray& Source::add_float_array(ExportIdentifiers& identifiers) {
    float_array = std::make_unique<FloatArray>();
    float_array->id = identifiers.identifier(float_array.get(), "FloatArray");
    return *float_array;
}

Accessor& Source::add_accessor(ExportIdentifiers& identifiers) {
    technique_common = std::make_unique<TechniqueCommon>();
    technique_common->accessor = std::make_unique<Accessor>();
    auto& accessor = *technique_common->accessor;
    accessor.source = "#" + identifiers.identifier(float_array.get(), "FloatArray");
    return accessor;
}

namespace {
constexpr std::size_t UNSET_INDEX = ~std::size_t{0};

struct DecodedSource {
    FloatArray const* array = nullptr;
    Accessor const* accessor = nullptr;
    std::uint64_t count = 0;
    std::uint64_t stride = 0;

    float component_at(std::uint64_t element, std::size_t parameter) const;
};

bool open_source(Source const* source, DecodedSource& decoded) {
    decoded.array = source->float_array.get();
    if (decoded.array == nullptr) {
        return false;
    }
    if (source->technique_common == nullptr) {
        return false;
    }
    decoded.accessor = source->technique_common->accessor.get();
    if (decoded.accessor == nullptr) {
        return false;
    }
    decoded.count = decoded.accessor->count;
    decoded.stride = decoded.accessor->stride;
    return decoded.stride * decoded.count <= decoded.array->values.size();
}

float DecodedSource::component_at(std::uint64_t element, std::size_t parameter) const {
    if (parameter == UNSET_INDEX) {
        return 0;
    }
    auto const position = element * stride + parameter;
    if (position >= array->values.size()) {
        return 0;
    }
    return static_cast<float>(array->values[position]);
}
}

bool Source::is_floating_point_type(std::string const& type) {
    return type == "float" || type == "double";
}

void Source::decode_vector3(std::vector<Vector3<float>>& values) const {
    values.clear();
    DecodedSource decoded;
    if (!open_source(this, decoded)) {
        return;
    }
    auto x_parameter = UNSET_INDEX;
    auto y_parameter = UNSET_INDEX;
    auto z_parameter = UNSET_INDEX;
    auto const& params = decoded.accessor->params;
    for (std::size_t index = 0; index != params.size(); ++index) {
        auto const& param = *params[index];
        if (!is_floating_point_type(param.type) || param.name.size() != 1) {
            continue;
        }
        auto const character = param.name[0];
        if (character == 'Y') {
            y_parameter = index;
        } else if (character == 'X') {
            x_parameter = index;
        } else if (character == 'Z') {
            z_parameter = index;
        }
    }
    values.reserve(decoded.count);
    for (std::uint64_t element = 0; element != decoded.count; ++element) {
        auto const x = decoded.component_at(element, x_parameter);
        auto const y = decoded.component_at(element, y_parameter);
        auto const z = decoded.component_at(element, z_parameter);
        values.push_back({.x = x, .y = y, .z = z});
    }
}

void Source::decode_vector2(std::vector<Vector2<float>>& values) const {
    values.clear();
    DecodedSource decoded;
    if (!open_source(this, decoded)) {
        return;
    }
    auto first_parameter = UNSET_INDEX;
    auto second_parameter = UNSET_INDEX;
    auto const& params = decoded.accessor->params;
    for (std::size_t index = 0; index != params.size(); ++index) {
        auto const& param = *params[index];
        if (!is_floating_point_type(param.type) || param.name.size() != 1) {
            continue;
        }
        auto const character = param.name[0];
        if (character == 'S' || character == 'X') {
            first_parameter = index;
        } else if (character == 'Y' || character == 'T') {
            second_parameter = index;
        }
    }
    values.reserve(decoded.count);
    for (std::uint64_t element = 0; element != decoded.count; ++element) {
        auto const first = decoded.component_at(element, first_parameter);
        auto const second = decoded.component_at(element, second_parameter);
        values.push_back({.x = first, .y = second});
    }
}

void Source::decode_color(std::vector<std::uint32_t>& values) const {
    values.clear();
    DecodedSource decoded;
    if (!open_source(this, decoded)) {
        return;
    }
    auto red_parameter = UNSET_INDEX;
    auto green_parameter = UNSET_INDEX;
    auto blue_parameter = UNSET_INDEX;
    auto alpha_parameter = UNSET_INDEX;
    auto const& params = decoded.accessor->params;
    for (std::size_t index = 0; index != params.size(); ++index) {
        auto const& param = *params[index];
        if (!is_floating_point_type(param.type) || param.name.size() != 1) {
            continue;
        }
        auto const character = param.name[0];
        if (character == 'B') {
            blue_parameter = index;
        } else if (character == 'G') {
            green_parameter = index;
        } else if (character == 'R') {
            red_parameter = index;
        } else if (character == 'A') {
            alpha_parameter = index;
        }
    }
    values.reserve(decoded.count);
    for (std::uint64_t element = 0; element != decoded.count; ++element) {
        auto const red = decoded.component_at(element, red_parameter);
        auto const green = decoded.component_at(element, green_parameter);
        auto const blue = decoded.component_at(element, blue_parameter);
        auto const alpha = decoded.component_at(element, alpha_parameter);
        PackedColor color;
        color.set_red_fraction(red);
        color.set_green_fraction(green);
        color.set_blue_fraction(blue);
        color.set_alpha_fraction(alpha);
        values.push_back(color.channels);
    }
}

void Source::decode_joint_names(std::vector<std::string>& joint_names) const {
    auto const* const technique = technique_common.get();
    if (technique == nullptr) {
        return;
    }
    auto const* const accessor = technique->accessor.get();
    if (accessor == nullptr) {
        return;
    }
    if (accessor->source[0] != '#') {
        return;
    }
    auto const count = accessor->count;
    if (count == 0) {
        return;
    }
    if (accessor->stride > 1) {
        return;
    }
    auto const* const identifier = accessor->source.c_str() + 1;
    for (auto const& param : accessor->params) {
        NameArray const* array = nullptr;
        if (param->type == "Name" || param->type == "name") {
            array = name_array.get();
        } else if (param->type == "IDREF") {
            array = idref_array.get();
        } else {
            continue;
        }
        if (array == nullptr) {
            continue;
        }
        if (array->id != identifier) {
            continue;
        }
        if (array->count != count) {
            continue;
        }
        if (array->names.size() != count) {
            continue;
        }
        joint_names = array->names;
        return;
    }
}

void Source::decode_inverse_bind_matrices(std::vector<Matrix4x4<float>>& inverse_binds) const {
    auto const* const technique = technique_common.get();
    if (technique == nullptr) {
        return;
    }
    auto const* const accessor = technique->accessor.get();
    if (accessor == nullptr) {
        return;
    }
    if (accessor->source[0] != '#') {
        return;
    }
    auto const count = accessor->count;
    if (count == 0) {
        return;
    }
    if (accessor->stride != 0x10) {
        return;
    }
    auto const* const identifier = accessor->source.c_str() + 1;
    for (auto const& param : accessor->params) {
        if (param->type != "float4x4") {
            continue;
        }
        auto const* const array = float_array.get();
        if (array == nullptr) {
            continue;
        }
        if (!string_equals(array->id, identifier)) {
            continue;
        }
        if (array->count != static_cast<std::uint32_t>(count << 4)) {
            continue;
        }
        if (array->count != array->values.size()) {
            continue;
        }
        inverse_binds.resize(count);
        for (std::uint64_t matrix = 0; matrix != count; ++matrix) {
            auto const* const values = array->values.data() + matrix * 16;
            std::array<float, 16> transposed;
            for (std::size_t element = 0; element != 16; ++element) {
                transposed[(element % 4) * 4 + element / 4] = static_cast<float>(values[element]);
            }
            inverse_binds[matrix] = matrix4x4_from_column_major(transposed.data());
        }
        return;
    }
}

std::vector<double> const* Source::decode_weight_values() const {
    auto const* const technique = technique_common.get();
    if (technique == nullptr) {
        return nullptr;
    }
    auto const* const accessor = technique->accessor.get();
    if (accessor == nullptr) {
        return nullptr;
    }
    if (accessor->params.empty()) {
        return nullptr;
    }
    auto const& type = accessor->params.front()->type;
    if (!string_equals(type, "float") && !string_equals(type, "double")) {
        return nullptr;
    }
    if (accessor->source[0] != '#') {
        return nullptr;
    }
    auto const* const array = float_array.get();
    if (array == nullptr) {
        return nullptr;
    }
    if (!string_equals(array->id, accessor->source.c_str() + 1)) {
        return nullptr;
    }
    if (array->count != accessor->count) {
        return nullptr;
    }
    if (array->count != array->values.size()) {
        return nullptr;
    }
    return &array->values;
}
}
