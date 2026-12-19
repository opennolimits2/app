#pragma once

#include "engine/file_path.hpp"
#include "engine/vector.hpp"
#include "nolimits/park_read_chunks.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {

struct JobState;

}

namespace nolimits {

struct BlockNode;
struct Park;
struct NLSpecialTrack;

struct ControlPanelLabel {
    engine::FilePath name;
    engine::IntrusivePointer<SceneObjectInstance> instance;
    engine::Vector3<float> position;
    BlockNode* block_node = nullptr;
    NLSpecialTrack* special_track = nullptr;
    bool placed_at_frame = false;
    bool has_color = false;
    std::uint32_t color = 0xff000000U;
    std::uint32_t function_identifier = 0xffffffffU;
};

ControlPanelLabel build_control_panel_label(engine::JobState* job_state, Park* park, std::uint32_t color, std::string const* name,
                                            std::string const* texture_path, float first, float second, float third);

}
