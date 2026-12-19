#pragma once

#include "engine/entity.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_object_create_element_interface.hpp"
#include "nolimits/final_render_static_lod_object2.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
struct FinalRenderStaticLODObject2CreateInterface : FinalRenderObjectCreateElementInterface {
    explicit FinalRenderStaticLODObject2CreateInterface(FinalRenderStaticLODObject2* owner);
    ~FinalRenderStaticLODObject2CreateInterface() override;
    std::int64_t element_count() const override;
    FinalRenderElement* element(std::size_t index) const override;

    engine::IntrusivePointer<FinalRenderStaticLODObject2> owner;
};
}
