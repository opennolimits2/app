#pragma once

#include "engine/bitmap.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/xml.hpp"

namespace engine {

struct JobState;

IntrusivePointer<Bitmap> load_embedded_bitmap(JobState& job, XMLTagElement const* parent, char const* name);
bool save_embedded_bitmap(JobState& job, Bitmap* bitmap, char const* name, XMLTagElement* parent);

}
