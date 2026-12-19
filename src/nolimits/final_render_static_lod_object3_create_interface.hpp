#pragma once

#include "engine/entity_message_user_defined.hpp"
#include "engine/game_object.hpp"
#include "engine/game_object_message.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_static_lod_object3.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
struct FinalRenderStaticLODObject3CreateInterface : FinalRenderObjectCreateElementInterface {
    explicit FinalRenderStaticLODObject3CreateInterface(FinalRenderStaticLODObject3* owner);
    ~FinalRenderStaticLODObject3CreateInterface() override;
    std::int64_t element_count() const override;
    FinalRenderElement* element(std::size_t index) const override;

    engine::IntrusivePointer<FinalRenderStaticLODObject3> owner;
};
}
