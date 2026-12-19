#include "engine/nlvm/nlvm_assembler.hpp"

#include <optional>
#include <string>

namespace engine::nlvm {
AssemblerMessage::AssemblerMessage(AssemblerMessageType message_type, char const* message_text, SourceLocation const& message_location)
    : text(message_text != nullptr ? message_text : ""), type(message_type), location(message_location) {}
}
