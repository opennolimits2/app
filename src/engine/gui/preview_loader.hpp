#pragma once

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/preview_information.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

namespace engine {
struct JobState;
}

namespace engine::gui {
struct PreviewLoader : RefObject {
    virtual bool read_information(JobState& job, FilePath const& path, PreviewInformation& information) = 0;
};
}
