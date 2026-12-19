#pragma once

#include "nolimits/test.hpp"

namespace nolimits::test {
struct TestNaNDetection : Test {
    using Test::Test;

    void run() const override;
};
}
