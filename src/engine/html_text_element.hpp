#pragma once

#include "engine/error_object.hpp"
#include "engine/html_element.hpp"

#include <cstdint>

namespace engine {
struct HTMLTextElement : HTMLElement {
    explicit HTMLTextElement(char const* text);

    bool is_text() const override;
    bool has_name(char const* candidate) const override;
    void dump(std::int32_t depth) override;
};
}
