#pragma once

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/step_coord.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
inline constexpr std::size_t INSTANCE_PANEL_INDEX = 0;
inline constexpr std::size_t OVERVIEW_PANEL_INDEX = 1;
inline constexpr std::size_t VERTEX_PANEL_INDEX = 2;
inline constexpr std::size_t ROLLPOINT_PANEL_INDEX = 3;
inline constexpr std::size_t PARAMETER_PANEL_INDEX = 4;
inline constexpr std::size_t TRIGGER_PANEL_INDEX = 5;
inline constexpr std::size_t SUPPORT_SETTINGS_PANEL_INDEX = 9;
inline constexpr std::size_t FREE_NODE_PANEL_INDEX = 10;
inline constexpr std::size_t PREFAB_PANEL_INDEX = 11;

struct NLSceneObject;
struct SceneObjectInstance;
struct MultiBrowserDialog;
struct Track;
struct CustomTrack;
struct RollPoint;

MultiBrowserDialog* obtain_file_browser(char const* category, engine::FilePath const& base, bool select_base);
enum class ScriptParameterType;

MultiBrowserDialog* open_file_browser(char const* category, engine::FilePath const& base, ScriptParameterType type);

}
