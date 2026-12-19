#pragma once

#include "engine/file_path.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>
#include <string>

namespace engine {
struct JobState;
struct XMLTagElement;
}

namespace engine::gui {
struct View;
struct Window;

void report_unexpected_tag(JobState& job, FilePath const& path, XMLTagElement const* element);
bool create_view(JobState& job, FilePath const& path, XMLTagElement* element, View* parent, RefObject* object_callback);
}
