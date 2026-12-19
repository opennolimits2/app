#pragma once

#include "engine/entity.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_object_create_element_interface.hpp"
#include "nolimits/final_render_static_single_object.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
struct FinalRenderStaticSingleObjectCreateInterface : FinalRenderObjectCreateElementInterface {
    explicit FinalRenderStaticSingleObjectCreateInterface(FinalRenderStaticSingleObject* owner);
    ~FinalRenderStaticSingleObjectCreateInterface() override;
    std::int64_t element_count() const override;
    FinalRenderElement* element(std::size_t index) const override;

    engine::IntrusivePointer<FinalRenderStaticSingleObject> owner;
};
}
