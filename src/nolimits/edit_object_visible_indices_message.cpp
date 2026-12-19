#include "nolimits/edit_object_visible_indices_message.hpp"

#include "nolimits/edit_object_draw_object.hpp"
#include "nolimits/pick_object.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
EditObjectVisibleIndicesMessage::EditObjectVisibleIndicesMessage(engine::Frustum const* frustum, std::uint32_t render_layers,
                                                                 std::vector<std::int64_t>* indices)
    : EntityMessageUserDefined(engine::GameObjectMessageType::user_defined, edit_object_visible_indices_identifier()),
      frustum(frustum),
      render_layers(render_layers),
      indices(indices) {
}
}
