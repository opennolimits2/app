#pragma once

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/prog_mesh_check_scene_callback.hpp"
#include "engine/ref_object.hpp"
#include "engine/shared_resource.hpp"
#include "nolimits/template_collision.hpp"

#include <memory>

namespace nolimits {
struct FinalRenderSharedResource : engine::SharedResource {
    explicit FinalRenderSharedResource(engine::RefObject* referenced);
    ~FinalRenderSharedResource() override;

    std::unique_ptr<TemplateCollision> collision;
    engine::IntrusivePointer<engine::RefObject> object;
};
}
