#pragma once

#include "engine/gui/gui_batches.hpp"
#include "engine/gui/gui_image_batch.hpp"
#include "engine/scalar_math.hpp"

#include <cstdint>
#include <functional>
#include <vector>

namespace engine::gui {
struct GuiBatchRegistry {
    std::vector<GuiImageBatch*> image_batches;
    std::vector<GuiTextBatch*> text_batches;
    bool head_mounted = false;

    explicit GuiBatchRegistry(bool head_mounted_mode);
    void initialize();
    void render(GuiRenderer* gui_renderer);

private:
    static float batch_depth_offset(bool head_mounted, bool front_layer);
};
}
