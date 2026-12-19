#pragma once

#include "engine/htmlbrowser/h_span.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::htmlbrowser {
struct HAnchor : HSpan {
    explicit HAnchor(std::string const& name);
    ~HAnchor() override;
    bool find_anchor(std::string const& name, std::int32_t* x, std::int32_t* y) override;

    std::string anchor_name;
};
}
