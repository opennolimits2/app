#pragma once

#include "engine/background_job.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/bitmap_loader.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace engine {

struct Bitmap;
struct FilePath;
struct JobState;

}

namespace engine::gui {

struct Size;

}

namespace nolimits {

struct Park;
struct NLCoaster;
struct Play;

void start_telemetry_play_session();
void stop_telemetry_play_session();

}
