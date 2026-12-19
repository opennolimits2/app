#pragma once

#include "engine/display_mode.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_rect_element_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/sizei.hpp"
#include "nolimits/settings_command.hpp"
#include "nolimits/setup_dialog.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct EntryHit;

struct KeySettingTableView : engine::gui::View {
    KeySettingTableView();
    ~KeySettingTableView() override;

    void apply_skin(engine::gui::Skin* skin) override;
    void focus_lost(engine::gui::FocusReason reason) override;
    void focus_gained(engine::gui::FocusReason reason) override;
    bool accepts_focus() override;
    void paint(engine::gui::Graphics* graphics) override;
    void size_changed(engine::gui::Size const* size) override;
    bool mouse_button(engine::MouseButton button, bool down, engine::gui::Point const* point, engine::KeyModifier const* modifiers) override;
    bool mouse_double_click(engine::MouseButton button, engine::gui::Point const* point) override;
    void propagate_command(std::int32_t edited_index, std::size_t command_index, SettingsCommand const& command, engine::MouseButton button);
    bool key_down(engine::KeyCode key, std::int32_t scan_code, engine::KeyAction action) override;
    bool character_typed(std::uint32_t character) override;

    engine::IntrusivePointer<engine::gui::Font> large_font;
    engine::IntrusivePointer<engine::gui::Font> title_font;
    engine::IntrusivePointer<engine::gui::GUIRectElementObject> highlight;
    std::vector<KeySettingEntry> entries;
    std::int32_t large_line_height = 0;
    std::int32_t padding = 0;
    std::int32_t spacing = 0;
    std::int32_t selected_entry = -1;
    std::uint8_t clear_code = 0;
    bool keyboard_mode = false;
    bool laying_out = false;
    bool waiting_for_input = false;

    void layout();
    void add_entry(KeySettingEntry const* entry);
    void entry_changed();
    KeySettingEntry const* entry(std::int32_t index) const;
    void set_key(std::uint8_t code);
    void set_second_key(std::uint8_t code);
    void set_alternative_code(std::uint8_t code);
    void set_second_alternative_code(std::uint8_t code);
    bool select_hit(EntryHit hit);
    bool fire_empty_event(engine::gui::ViewEvent type, std::int32_t argument);
    void select_found_entry(std::int64_t found);
    EntryHit hit_test(engine::gui::Point const* point) const;
};
}
