#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_batches.hpp"
#include "engine/vector.hpp"
#include "nolimits/message_entry.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
struct MessageQueue;

struct QueuedMessageList {
    std::uint32_t delay = 0;
    bool centered = false;
    std::vector<std::unique_ptr<MessageEntry>> messages;
    void build_image_message(MessageQueue* messages, engine::JobState* job, std::string* path, std::int32_t width, std::int32_t height);
};
}
