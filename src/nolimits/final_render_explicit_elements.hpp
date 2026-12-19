#pragma once

#include "engine/file_path.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_object_create_element_interface.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct FinalRenderExplicitElements : FinalRenderObjectCreateElementInterface {
    ~FinalRenderExplicitElements() override;
    std::int64_t element_count() const override;
    FinalRenderElement* element(std::size_t index) const override;

    std::vector<FinalRenderElement*> elements;

    void append(FinalRenderElement* element);
};
}
