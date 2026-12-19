#pragma once

namespace engine::gui {
struct Converter {
    virtual ~Converter() = default;

    virtual double convert(double value) const = 0;
    virtual double convert_back(double value) const = 0;
};
}
