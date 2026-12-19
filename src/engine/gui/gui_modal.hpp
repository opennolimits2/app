#pragma once

#include <cstdint>

namespace engine {

inline std::int32_t nested_event_loop_depth = 0;
bool process_messages(bool wait);
void renderer_pump_messages();
void renderer_post_close_request();

}

namespace engine::gui {

bool modal_loop_renders_frames();

}
