#include "nolimits/coaster.hpp"

#include "engine/allege.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/air_drag_friction_model.hpp"
#include "nolimits/linear_drag_friction_model.hpp"
#include "nolimits/per_bogie_friction_model.hpp"
#include "nolimits/units.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace nolimits {
namespace {
FrictionTerms per_bogie_friction_terms(CoasterStyleId style_id) {
    switch (style_id) {
    case CoasterStyleId::gci_wooden:
        return {.rolling_resistance = 0x1.4467381d7dbf4p-8, .linear_term = 0.00099, .air_drag = 1.08e-05};
    case CoasterStyleId::ptc2_wooden:
    case CoasterStyleId::premier:
        return {.rolling_resistance = 0x1.f8a0902de00d1p-9, .linear_term = 0x1.cd5f99c38b04cp-11, .air_drag = 6e-06};
    case CoasterStyleId::ptc3_wooden:
        return {.rolling_resistance = 0.0044, .linear_term = 0.00099, .air_drag = 7.2e-06};
    case CoasterStyleId::morgan_wooden:
        return {.rolling_resistance = 0.00605, .linear_term = 0x1.3d31b9b66f934p-10, .air_drag = 1.2e-05};
    case CoasterStyleId::vekoma_junior:
        return {.rolling_resistance = 0x1.f8a0902de00d1p-9, .linear_term = 0.00077, .air_drag = 8.4e-06};
    case CoasterStyleId::vekoma_flying_dutchman:
        return {.rolling_resistance = 0.01045, .linear_term = 0x1.cd5f99c38b04cp-10, .air_drag = 1.8e-05};
    case CoasterStyleId::gravity_group_timberliner:
        return {.rolling_resistance = 0.0005225, .linear_term = 0x1.42f61ed5ae1cfp-11, .air_drag = 3.3e-06};
    default:
        return {.rolling_resistance = 0.0055, .linear_term = 0.0011, .air_drag = 1.2e-05};
    }
}

std::unique_ptr<FrictionModel> make_per_bogie_friction_model(std::int32_t bogie_count, FrictionTerms const& terms) {
    auto model = std::make_unique<PerBogieFrictionModel>();
    auto const scale = static_cast<double>(bogie_count);
    model->constant = engine::non_negative(terms.rolling_resistance * scale);
    model->linear = engine::non_negative(terms.linear_term.value_or(0.0) * scale);
    model->quadratic = engine::non_negative(terms.air_drag * scale);
    return model;
}

std::unique_ptr<FrictionModel> make_linear_drag_friction_model(double constant, double linear, double quadratic) {
    auto model = std::make_unique<LinearDragFrictionModel>();
    model->constant = engine::non_negative(units::acceleration(constant));
    model->linear = engine::non_negative(linear);
    model->quadratic = engine::non_negative(quadratic);
    return model;
}

std::unique_ptr<FrictionModel> make_air_drag_friction_model(double constant, double quadratic) {
    auto model = std::make_unique<AirDragFrictionModel>();
    model->constant = engine::non_negative(units::acceleration(constant));
    model->quadratic = engine::non_negative(quadratic);
    return model;
}

}

FrictionTerms friction_terms(CoasterStyle const& coaster_style, FrictionModelType type, std::array<double, 2> const& custom_friction) {
    auto const& shape = coaster_style.train_shape;
    switch (type) {
    case FrictionModelType::low_air_drag: {
        auto const& low_air_drag = shape.low_air_drag_parameters;
        FrictionTerms terms{.rolling_resistance = low_air_drag[0], .air_drag = low_air_drag[2]};
        if (low_air_drag[1] != 0.0) {
            terms.linear_term = low_air_drag[1];
        }
        return terms;
    }
    case FrictionModelType::linear_drag: {
        auto const& linear_drag = shape.linear_drag_parameters;
        return {.rolling_resistance = linear_drag[0], .linear_term = linear_drag[1], .air_drag = linear_drag[2]};
    }
    case FrictionModelType::per_bogie_friction:
        return per_bogie_friction_terms(coaster_style.style_id);
    case FrictionModelType::custom:
        return {.rolling_resistance = custom_friction[0], .air_drag = custom_friction[1]};
    default:
        return {.rolling_resistance = shape.standard_air_drag_parameters[0], .air_drag = shape.standard_air_drag_parameters[1]};
    }
}

std::array<double, 2> custom_friction_start(FrictionTerms const& terms, FrictionModelType type, std::int32_t bogie_count) {
    if (type != FrictionModelType::per_bogie_friction) {
        return {terms.rolling_resistance, terms.air_drag};
    }
    auto const scale = static_cast<double>(bogie_count);
    return {units::g_force(terms.rolling_resistance * scale), terms.air_drag * scale};
}

void NLCoaster::update_friction_model() {
    friction_model.reset();
    track_speeds_computed = false;
    refined_track_speeds_computed = false;
    ASSERT(style != nullptr);
    auto const& coaster_style = *style;
    auto const terms = friction_terms(coaster_style, friction_model_type, {custom_friction_constant, custom_friction_quadratic});
    if (friction_model_type == FrictionModelType::per_bogie_friction) {
        friction_model = make_per_bogie_friction_model(friction_bogie_count(coaster_style), terms);
        return;
    }
    if (terms.linear_term.has_value()) {
        friction_model = make_linear_drag_friction_model(terms.rolling_resistance, *terms.linear_term, terms.air_drag);
        return;
    }
    friction_model = make_air_drag_friction_model(terms.rolling_resistance, terms.air_drag);
}
}
