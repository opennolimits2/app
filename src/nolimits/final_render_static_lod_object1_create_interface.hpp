#pragma once

#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/final_render_object_create_element_interface.hpp"
#include "nolimits/final_render_static_game_object.hpp"
#include "nolimits/final_render_static_lod_object1.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
struct FinalRenderStaticLODObject1CreateInterface : FinalRenderObjectCreateElementInterface {
    explicit FinalRenderStaticLODObject1CreateInterface(FinalRenderStaticLODObject1* owner);
    ~FinalRenderStaticLODObject1CreateInterface() override;
    std::int64_t element_count() const override;
    FinalRenderElement* element(std::size_t index) const override;

    engine::IntrusivePointer<FinalRenderStaticLODObject1> owner;
};
}
