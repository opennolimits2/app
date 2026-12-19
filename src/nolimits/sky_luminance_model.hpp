#pragma once

#include "engine/background_job.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/perez_coefficients.hpp"
#include "nolimits/sky_model.hpp"

#include <array>

namespace nolimits {
struct SkyLuminanceModel {
    PerezCoefficients luminance;
    PerezCoefficients chromaticity_x;
    PerezCoefficients chromaticity_y;
    double zenith_luminance = 0;
    double zenith_chromaticity_x = 0;
    double zenith_chromaticity_y = 0;
    double turbidity = 0;
    double sun_zenith = 0;
    float inscattering_scale = 0;
    float sun_parameter = 0;
    double sun_azimuth = 0;
    double raw_zenith_luminance = 0;
    double raw_zenith_chromaticity_x = 0;
    double raw_zenith_chromaticity_y = 0;
    engine::Vector3<float> sun_color;
    engine::Vector3<float> rayleigh_total_color;
    engine::Vector3<float> mie_total_color;
    engine::Vector3<float> rayleigh_angular_color;
    engine::Vector3<float> mie_angular_color;
    std::array<engine::Vector3<float>, 1801> mie_phase_table;
    std::array<SkyAmbientSample, 64> mie_ambient;
    std::array<SkyAmbientSample, 64> rayleigh_ambient;

    explicit SkyLuminanceModel(float initial_inscattering_scale);
    engine::Vector3<float> color(double zenith_angle, double sun_angle) const;
    void update(double new_turbidity, double new_sun_zenith, double zenith_luminance_value, double new_sun_azimuth, float new_sun_parameter);
    void update_scattering(double new_sun_azimuth, float new_sun_parameter);
    void update_sun_color();
    void integrate_ambient(double zenith, double azimuth, engine::Vector3<float>* mie_light, engine::Vector3<float>* rayleigh_light) const;
    std::array<engine::Vector4<float>, 8> environment_parameters(bool underwater, float value) const;
    engine::Vector3<float> mie_phase_at(double position) const;

private:
    static double angle_from_cosine(double cosine);
    static double rayleigh_phase(double angle);
    static std::array<engine::Vector3<double>, MIE_PHASE_SOURCE_COUNT> const& mie_phase_source();
    static SunSpectrum const& sun_ozone_absorption();
    static SunSpectrum const& sun_mixed_gas_absorption();
    static SunSpectrum const& sun_water_vapor_absorption();
    static SunSpectrum const& sun_solar_irradiance();
    static std::array<engine::Vector3<double>, SUN_SPECTRUM_SAMPLES> const& sun_color_matching();
    static SkySpectrum const& sky_rayleigh_spectrum();
    static SkySpectrum const& sky_mie_spectrum();
    static std::array<engine::Vector3<double>, SKY_SPECTRUM_SAMPLES> const& sky_color_matching();
};
}
