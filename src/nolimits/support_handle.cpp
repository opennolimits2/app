#include "nolimits/support_handle.hpp"

#include "engine/text_format.hpp"

#include <string>

namespace nolimits {
std::string SupportHandle::text() const {
    std::string text;
    switch (type) {
    case SupportHandleType::none:
        text.assign("None");
        break;
    case SupportHandleType::free_node:
        engine::format_text(text, "Free Node %d", index);
        break;
    case SupportHandleType::footer_node:
        engine::format_text(text, "Footer %d", index);
        break;
    case SupportHandleType::rail_node:
        engine::format_text(text, "Rail Node %d %d %d", index, sub_index, rail_index);
        break;
    case SupportHandleType::beam_node:
        engine::format_text(text, "Beam Node %d %d", index, sub_index);
        break;
    case SupportHandleType::beam:
        engine::format_text(text, "Beam %d", index);
        break;
    case SupportHandleType::rail_connector:
        engine::format_text(text, "Rail Connector %d %d", index, sub_index);
        break;
    default:
        text.assign("Unknown");
        break;
    }
    return text;
}
}
