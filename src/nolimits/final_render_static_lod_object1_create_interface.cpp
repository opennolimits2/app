#include "nolimits/final_render_static_lod_object1_create_interface.hpp"

#include "engine/intrusive_pointer.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_static_lod_object1.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
FinalRenderStaticLODObject1CreateInterface::FinalRenderStaticLODObject1CreateInterface(FinalRenderStaticLODObject1* owner) : owner(engine::IntrusivePointer<FinalRenderStaticLODObject1>::retained(owner)) {
}

FinalRenderStaticLODObject1CreateInterface::~FinalRenderStaticLODObject1CreateInterface() = default;

std::int64_t FinalRenderStaticLODObject1CreateInterface::element_count() const {
    return owner->level_of_detail_count;
}

FinalRenderElement* FinalRenderStaticLODObject1CreateInterface::element(std::size_t index) const {
    return &owner->elements.data()[index];
}
}
