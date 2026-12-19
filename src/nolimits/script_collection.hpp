#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "nolimits/script.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace engine {

struct RefObject;
struct XMLTagElement;

}

namespace engine::gui {
struct Window;
}

namespace engine::nlvm {
struct VMState;
}

namespace nolimits {

struct ScriptRunner;

enum class ScriptParameterType {
    bool_value = 0,
    int_value = 1,
    double_value = 2,
    string_value = 3,
    coaster = 4,
    trigger = 5,
    block_section = 6,
    special_track = 7,
    resource_any = 8,
    resource_text = 9,
    resource_audio = 10,
    resource_video = 11,
    separator = 12,
};

struct ScriptParameter {
    std::string label;
    std::string description;
    std::string id;
    std::string enums;
    std::string light_name_pattern;
    engine::FilePath resource_path;
    std::string default_text;
    double default_double = 0;
    std::int32_t default_int = 0;
    bool default_bool_value = false;
    ScriptParameterType type = ScriptParameterType::bool_value;
    bool light_toggle = false;

    void normalize_enums();
    void shrink_main_texts();
    void save(engine::JobState& job, engine::FilePath const& base_directory, engine::XMLTagElement* environment) const;
    bool parse(engine::JobState& job, engine::XMLTagElement const& element, engine::FilePath const& path);
};

struct ScriptCollection {
    std::vector<Script> scripts;
    std::vector<engine::FilePath> script_files;
    std::vector<ScriptParameter> parameters;

    void clear();
    void shrink_to_fit();
    void load(engine::JobState& job, engine::XMLTagElement const& element, engine::FilePath const& path);
    void save(engine::JobState& job, engine::XMLTagElement* environment, engine::FilePath const& base_directory) const;
    void update_script_buttons(engine::gui::Window* window, engine::FilePath const& base, bool keeps_selection);
    void fill_script_list(engine::gui::Window* window, engine::FilePath const& base, std::int32_t selection, bool keeps_selection);
    void create_environment_scripts(engine::JobState* job, ScriptRunner* runner, std::vector<engine::IntrusivePointer<engine::nlvm::VMState>>* states, engine::RefObject* native_object,
                                    bool second_mode_blocked, std::int32_t owner_index) const;
    bool add_description(engine::gui::Window* window, char const* base_text, engine::FilePath const& base);
    bool add_description_file(engine::gui::Window* window, char const* base_text, engine::FilePath const& base);
    void remove_selected_script(engine::gui::Window* window, engine::FilePath const& base);
    bool edit_selected_script(engine::gui::Window* window, char const* base_text, engine::FilePath const& base);
    void update_parameter_buttons(engine::gui::Window* window, engine::FilePath const& base, bool keeps_selection);
    void fill_parameter_list(engine::gui::Window* window, engine::FilePath const& base, std::int32_t selection, bool keeps_selection);
    bool add_parameter(engine::gui::Window* window, char const* base_text, engine::FilePath const& base);
    void remove_selected_parameter(engine::gui::Window* window, engine::FilePath const& base);
    bool edit_selected_parameter(engine::gui::Window* window, char const* base_text, engine::FilePath const& base);
    bool move_selected_parameter(engine::gui::Window* window, engine::FilePath const& base, std::int32_t offset);
    void assign(ScriptCollection const& source);
    ScriptParameter const* find_parameter(std::string const* name) const;

private:
    bool has_parameter_with_id(std::string const& id) const;
};

}
