#pragma once

#include "engine/gui/gui_converter.hpp"
#include "nolimits/main_run.hpp"

namespace nolimits {
struct GForceConverter : engine::gui::Converter {
    double convert(double value) const override;
    double convert_back(double value) const override;
    static GForceConverter& instance();
};
}
