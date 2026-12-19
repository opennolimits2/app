#pragma once

namespace engine {
struct FourierComplex {
    float real = 0;
    float imaginary = 0;

    FourierComplex butterfly_sum(FourierComplex odd, FourierComplex even) const {
        auto const product_real = real * odd.real + -odd.imaginary * imaginary;
        auto const product_imaginary = real * odd.imaginary + odd.real * imaginary;
        return {.real = even.real + product_real, .imaginary = even.imaginary + product_imaginary};
    }

    FourierComplex butterfly_difference(FourierComplex odd, FourierComplex even) const {
        auto const product_real = real * odd.real + -odd.imaginary * imaginary;
        auto const product_imaginary = real * odd.imaginary + odd.real * imaginary;
        return {.real = even.real - product_real, .imaginary = even.imaginary - product_imaginary};
    }
};
}
