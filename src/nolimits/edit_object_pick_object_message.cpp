#include "nolimits/edit_object_pick_object_message.hpp"

#include "nolimits/edit_object_draw_object.hpp"
#include "nolimits/pick_object.hpp"

namespace nolimits {
EditObjectPickObjectMessage::EditObjectPickObjectMessage()
    : EntityMessageUserDefined(engine::GameObjectMessageType::user_defined, edit_object_pick_object_identifier()) {
}
}
