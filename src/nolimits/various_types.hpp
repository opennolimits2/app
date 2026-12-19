#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/entity.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "nolimits/section.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct StandardMesh;
}

namespace nolimits {
void const* registerable_entity_object_interface_identifier();
void const* external_ride_camera_interface_identifier();
void const* interaction_object_interface_identifier();

void sanitize_external_camera_matrix(engine::Matrix4x4<float>& matrix);

struct TunnelProfile;

struct TunnelTriangle {
    std::array<engine::Vector3<float>, 3> corners;
};

template <std::uint64_t engine::nlvm::VirtualMachine::*consumed_ticks>
struct ConsumedTicksGreater {
    bool operator()(engine::IntrusivePointer<engine::nlvm::VirtualMachine> const& left, engine::IntrusivePointer<engine::nlvm::VirtualMachine> const& right) const {
        return left.get()->*consumed_ticks > right.get()->*consumed_ticks;
    }
};

}
