#pragma once

namespace nolimits {
struct PerezCoefficients {
    double a = 0;
    double b = 0;
    double c = 0;
    double d = 0;
    double e = 0;

    double evaluate(double cosine_zenith, double sun_angle, double squared_cosine_sun) const;
    double reference(double sun_zenith, double squared_cosine_sun) const;
    double sample(double zenith_term, double angle_term, double squared_cosine) const;
};
}
