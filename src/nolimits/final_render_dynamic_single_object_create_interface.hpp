#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_dynamic_single_object.hpp"
#include "nolimits/final_render_object_create_element_interface.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
struct FinalRenderDynamicSingleObjectCreateInterface : FinalRenderObjectCreateElementInterface {
    explicit FinalRenderDynamicSingleObjectCreateInterface(FinalRenderDynamicSingleObject* owner);
    ~FinalRenderDynamicSingleObjectCreateInterface() override;
    std::int64_t element_count() const override;
    FinalRenderElement* element(std::size_t index) const override;

    engine::IntrusivePointer<FinalRenderDynamicSingleObject> owner;
};
}
