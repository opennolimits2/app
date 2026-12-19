#pragma once

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/image_proxy.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mutex.hpp"
#include "engine/ref_object.hpp"
#include "engine/thread.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::gui {

enum class PreviewTaskState {
    empty,
    queued,
    loading,
    loaded,
    failed,
};

struct PreviewImageManagerImpl;

}
