#include "engine/gui/preview_task.hpp"

#include "engine/gui/gui_preview_image_manager.hpp"
#include "engine/gui/preview_information.hpp"
#include "engine/gui/preview_loader.hpp"
#include "engine/job_state.hpp"
#include "engine/scalar_math.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>

namespace engine::gui {
std::int32_t PreviewTask::round_half_away(float value) {
    auto const offset = !(value >= 0.0f) ? -0.49999988f : 0.5f;
    return truncated_to_int32(value + offset);
}

bool PreviewTask::is_same_request(PreviewTask const& wanted) const {
    return path.text == wanted.path.text && width == wanted.width && height == wanted.height && loader == wanted.loader;
}

void PreviewTask::reset() {
    loader.reset();
    bitmap.reset();
    state = PreviewTaskState::empty;
    width = 0;
    height = 0;
}

void PreviewTask::load_preview() {
    if (loader == nullptr || path.text.empty()) {
        state = PreviewTaskState::failed;
        return;
    }
    JobState job;
    PreviewInformation information;
    static_cast<PreviewLoader*>(loader.get())->read_information(job, path, information);
    text = information.details.empty() ? information.summary : information.details;
    if (information.bitmap.get() == nullptr) {
        state = PreviewTaskState::failed;
        return;
    }
    auto loaded = IntrusivePointer<engine::Bitmap>::retained(information.bitmap.get());
    auto const aspect = static_cast<float>(loaded->size.width) / static_cast<float>(loaded->size.height);
    auto const requested_width = static_cast<float>(width);
    auto first = round_half_away(aspect * requested_width);
    auto second = height;
    if (width < first) {
        second = round_half_away(requested_width / aspect);
        first = width;
    }
    loaded->resize({.width = first > 1 ? std::min(first, width) : 1, .height = second > 1 ? std::min(second, height) : 1}, true, true);
    loaded->resize_canvas({.width = width, .height = height}, 0xffffff, (width - loaded->size.width) / 2, (height - loaded->size.height) / 2);
    bitmap = loaded;
    state = PreviewTaskState::loaded;
}
}
