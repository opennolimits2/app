#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/render_list_node.hpp"
#include "nolimits/final_render_element.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
struct FinalRenderObjectCreateElementInterface {
    virtual ~FinalRenderObjectCreateElementInterface() = default;
    virtual std::int64_t element_count() const = 0;
    virtual NLFinalRenderElement* element(std::size_t index) const = 0;
};
}
