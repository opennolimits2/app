#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

struct BackgroundJob;
struct DynamicDraw;
struct Shader;

}

namespace nolimits {


struct EditObjectDrawObject;

inline EditObjectDrawObject* pending_edit_object_draw_head = nullptr;
engine::Shader* edit_object_draw_shader();

}
