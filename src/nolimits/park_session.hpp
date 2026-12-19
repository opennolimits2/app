#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/park_package.hpp"

#include <cstdint>
#include <memory>

namespace engine {
struct Texture;
}

namespace nolimits {

struct Park;

inline Park* rendered_park = nullptr;
inline engine::IntrusivePointer<engine::RefObject> wind_sound_handle;
inline engine::IntrusivePointer<engine::RefObject> click_sound_handle;
void set_rendered_park(Park* park);
void set_park(Park* park, bool rendered);
inline std::unique_ptr<ParkPackage> park_package;
bool is_park_modified();
void set_park_modified();
void clear_park_modified();
engine::FilePath park_file_path();
void show_park_title(engine::FilePath const& path, bool read_only);
void unload_park(engine::JobState& job);

constexpr std::int32_t FIRST_GLOBAL_TEXTURE_SLOT = 0xb;
constexpr std::int32_t SECOND_GLOBAL_TEXTURE_SLOT = 0xc;

void remove_global_texture(std::int32_t slot, std::shared_ptr<engine::Texture> const& texture);

void release_park();

}
