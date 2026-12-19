#include "nolimits/park_frame.hpp"

#include "engine/dynamic_clouds_object.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/render_pass_creation.hpp"
#include "engine/renderer_context.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/weather.hpp"

#include <utility>

namespace nolimits {

namespace {

constexpr auto edit_object_draw_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::packed_color;

}

void flush_pending_scene_objects(engine::RendererContext* context) {
    auto* object = pending_edit_object_draw_head;
    if (object == nullptr) {
        return;
    }
    auto* const draw = engine::begin_dynamic_draw(context, edit_object_draw_shader(), &edit_object_draw_flags);
    do {
        object->draw(&object->draw_view, draw);
        object = std::exchange(object->next_pending_draw, nullptr);
    } while (object != nullptr);
    engine::end_dynamic_draw(draw);
    pending_edit_object_draw_head = nullptr;
}

engine::Shader* edit_object_draw_shader() {
    return edit_object_shared_shader.lock()->shader.get();
}

}
