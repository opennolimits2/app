#pragma once

#include "engine/gui/gui_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/tree_tool.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct XMLTagElement;
}

namespace engine::gui {
struct ComboBoxView;
struct DataExchange;
struct GUIObject;
struct ObjectEventData;
}

namespace nolimits {

struct TreeToolChoice {
    std::string name;
    std::int32_t value = 0;
    bool is_default = false;
};

struct TreeToolChoiceMapping {
    std::int32_t key = 0;
    std::int32_t value = 0;
};

struct TreeToolWindowIntern : engine::gui::Dialog {
    TreeToolWindowIntern();
    ~TreeToolWindowIntern() override;

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    std::vector<TreeToolChoice> leaf_color_sets;
    std::vector<TreeToolChoiceMapping> leaf_color_set_mappings;
    std::vector<TreeToolChoice> stem_color_sets;
    std::vector<TreeToolChoiceMapping> stem_color_set_mappings;
    std::vector<TreeToolChoice> sprite_resolutions;
    std::vector<TreeToolChoiceMapping> sprite_resolution_mappings;
    std::vector<TreeToolChoice> lighting_modes;
    std::vector<TreeToolChoiceMapping> lighting_mode_mappings;
    TreeToolSettings settings;

    void refresh_controls();
    void start();
    void choose_lod_file(std::uint32_t index);
    void choose_output_folder();
    void load_setup();
    void save_setup();

private:
    static void add_choice(std::vector<TreeToolChoice>& choices, char const* name, std::int32_t value, bool is_default);
    static void fill_combo_box(engine::gui::ComboBoxView* combo_box, std::vector<TreeToolChoice> const& choices);
    static std::int32_t exchange_choice(engine::gui::DataExchange* exchange, char const* name, std::vector<TreeToolChoice> const& choices,
                                        std::vector<TreeToolChoiceMapping> const& mappings, std::int32_t key);
    void read_setup(engine::JobState& job, engine::XMLTagElement const* setup, engine::FilePath const& directory);
    void write_setup(engine::XMLTagElement* setup, engine::FilePath const& directory) const;
};

struct TreeToolWindow {
    engine::IntrusivePointer<TreeToolWindowIntern> intern;

    TreeToolWindow();
    TreeToolWindow(TreeToolWindow const&) = delete;
    TreeToolWindow& operator=(TreeToolWindow const&) = delete;
    ~TreeToolWindow();
    bool is_open() const;
    void show();
};

}
