#include "nolimits/final_render_shared_resource.hpp"

#include "engine/file.hpp"
#include "engine/system.hpp"
#include "nolimits/section_device_meshes.hpp"

namespace nolimits {
FinalRenderSharedResource::FinalRenderSharedResource(engine::RefObject* referenced)
    : object(engine::IntrusivePointer<engine::RefObject>::retained(referenced)) {
}

FinalRenderSharedResource::~FinalRenderSharedResource() = default;
}
