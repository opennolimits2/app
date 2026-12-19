#include "nolimits/perez_coefficients.hpp"

#include "nolimits/park.hpp"

#include <cmath>

namespace nolimits {
double PerezCoefficients::evaluate(double cosine_zenith, double sun_angle, double squared_cosine_sun) const {
    auto const zenith_term = a * std::exp(b / cosine_zenith) + 1.0;
    auto const sun_term = c * std::exp(d * sun_angle) + 1.0;
    auto const scattering_term = e * squared_cosine_sun + sun_term;
    return zenith_term * scattering_term;
}

double PerezCoefficients::reference(double sun_zenith, double squared_cosine_sun) const {
    auto const zenith_term = a * std::exp(b) + 1.0;
    auto const sun_term = c * std::exp(sun_zenith * d) + 1.0;
    auto const scattering_term = e * squared_cosine_sun + sun_term;
    return zenith_term * scattering_term;
}

double PerezCoefficients::sample(double zenith_term, double angle_term, double squared_cosine) const {
    auto const sun_term = c * angle_term + 1.0;
    auto const scattering_term = e * squared_cosine + sun_term;
    return zenith_term * scattering_term;
}
}
