#include "nolimits/track_lod_mesh.hpp"

#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/track.hpp"

#include <algorithm>

namespace nolimits {
void TrackLodMesh::add_reference(engine::RefObject* reference) {
    if (reference == nullptr) {
        return;
    }
    if (std::ranges::find(references, reference, &engine::IntrusivePointer<engine::RefObject>::get) != references.end()) {
        return;
    }
    references.push_back(engine::IntrusivePointer<engine::RefObject>::retained(reference));
}

bool TrackLodMesh::can_merge(TrackLodMesh const* other) const {
    if (has_secondary_mesh != other->has_secondary_mesh) {
        return false;
    }
    if (level != other->level) {
        return false;
    }
    if (mesh == nullptr || other->mesh == nullptr) {
        return true;
    }
    return mesh->can_merge(other->mesh.get());
}

void TrackLodMesh::merge(TrackLodMesh const* other) {
    auto* const incoming = other->mesh.get();
    if (mesh != nullptr) {
        if (incoming != nullptr) {
            mesh->merge(incoming);
            for (auto const& reference : other->references) {
                add_reference(reference.get());
            }
        }
    } else if (incoming != nullptr) {
        mesh = other->mesh;
    }
    has_secondary_mesh = has_secondary_mesh && other->has_secondary_mesh;
}
}
