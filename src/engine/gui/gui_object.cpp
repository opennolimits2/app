#include "engine/gui/gui_object.hpp"

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/gui_window_draw.hpp"
#include "engine/gui/gui_window_loader.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/key_name.hpp"
#include "engine/wide_text.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace engine::gui {

GUIObject::GUIObject() = default;

GUIObject::~GUIObject() = default;

void GUIObject::set_identifier(char const* new_identifier) {
    identifier.assign(new_identifier);
}

void GUIObject::set_identifier_string(std::string const& new_identifier) {
    identifier = new_identifier;
}

bool GUIObject::set_text(char const* new_text) {
    if (text == new_text) {
        return false;
    }
    text.assign(new_text);
    assign_wide_from_utf8(wide_text, text.c_str());
    return true;
}

bool GUIObject::set_text_string(std::string const& new_text) {
    if (text == new_text) {
        return false;
    }
    text = new_text;
    assign_wide_from_utf8(wide_text, text.c_str());
    return true;
}

void GUIObject::apply_skin_style(Skin*, SkinClass*, SkinStyle const*) {}

bool GUIObject::has_identifier(char const* candidate) const {
    return identifier == candidate;
}

char const* GUIObject::skin_class_name() const {
    std::abort();
}

SkinStyle* GUIObject::skin_style() const {
    auto const* current_skin = skin();
    if (current_skin == nullptr) {
        return nullptr;
    }
    auto const* skin_class = current_skin->find_class(skin_class_name());
    if (skin_class == nullptr) {
        return nullptr;
    }
    return skin_class->find_style(skin_style_name.empty() ? "standard" : skin_style_name.c_str());
}

Window* GUIObject::containing_window() const {
    return nullptr;
}

std::int32_t GUIObject::integer_property(char const*) const {
    return 0;
}

bool GUIObject::is_in_state(std::int32_t state) const {
    switch (static_cast<State>(state)) {
    case State::active: {
        if (!is_application_active()) {
            return false;
        }
        auto const* owner = containing_window();
        return owner != nullptr && owner->active;
    }
    case State::inactive: {
        if (!is_application_active()) {
            return true;
        }
        auto const* owner = containing_window();
        return owner == nullptr || !owner->active;
    }
    case State::linear_blending:
        return true;
    case State::window_shadows: {
        auto const* owner = containing_window();
        return owner != nullptr && !has_flag(owner->style, WindowStyle::without_shadow);
    }
    default:
        return false;
    }
}

void GUIObject::set_enabled(bool) {}

bool GUIObject::is_enabled() const {
    return is_in_state(static_cast<std::int32_t>(State::enabled));
}

bool GUIObject::handle_object_event(ObjectEventData const*) {
    return false;
}

bool GUIObject::press_if_enabled() {
    return false;
}

void GUIObject::set_disabled_message(char const*) {}

View* GUIObject::as_view() {
    return nullptr;
}

bool GUIObject::string_property(char const*, std::string*) {
    return false;
}

void GUIObject::apply_skin(Skin* applied) {
    auto* skin_class = applied->find_class(skin_class_name());
    if (skin_class == nullptr) {
        return;
    }
    auto const* style = skin_style();
    if (style == nullptr) {
        return;
    }
    apply_skin_style(applied, skin_class, style);
}

void GUIObject::set_skin_style_name(std::string const& name) {
    if (skin_style_name != name) {
        skin_style_name = name;
        apply_current_skin();
    }
}

void GUIObject::apply_current_skin() {
    auto* current = skin();
    if (current == nullptr) {
        return;
    }
    apply_skin(current);
}

void GUIObject::set_shortcut_keys(std::int32_t key, std::int32_t first_modifier, std::int32_t second_modifier) {
    if (key == 0) {
        return;
    }
    if (first_modifier == 0) {
        shortcut_keys[0] = static_cast<std::uint8_t>(key);
        return;
    }
    if (second_modifier == 0) {
        shortcut_keys[0] = static_cast<std::uint8_t>(first_modifier);
        shortcut_keys[1] = static_cast<std::uint8_t>(key);
        return;
    }
    shortcut_keys[0] = static_cast<std::uint8_t>(first_modifier);
    shortcut_keys[1] = static_cast<std::uint8_t>(second_modifier);
    shortcut_keys[2] = static_cast<std::uint8_t>(key);
}

void GUIObject::format_shortcut_keys(std::string* text) const {
    std::string part;
    text->clear();
    if (shortcut_keys[0] != 0 && key_name(shortcut_keys[0], &part)) {
        text->append(part);
    }
    for (auto const key : {shortcut_keys[1], shortcut_keys[2]}) {
        if (key == 0) {
            continue;
        }
        if (!text->empty()) {
            text->push_back(' ');
        }
        if (key_name(key, &part)) {
            text->append(part);
        }
    }
}

std::uint32_t GUIObject::color_property(char const* name) const {
    return static_cast<std::uint32_t>(integer_property(name));
}

void GUIObject::draw_skin(Graphics* graphics, char const* class_name) {
    auto* const current_skin = skin();
    if (current_skin == nullptr) {
        return;
    }
    auto* const skin_class = current_skin->find_class(class_name != nullptr ? class_name : skin_class_name());
    if (skin_class == nullptr) {
        return;
    }
    auto* const style = skin_class->find_style(skin_style_name.empty() ? "standard" : skin_style_name.c_str());
    if (style == nullptr) {
        return;
    }
    style->draw(graphics, current_skin, this);
}

void GUIObject::set_event_callback_object(RefObject* callback) {
    if (event_callback.get() == callback) {
        return;
    }
    event_callback = IntrusivePointer<RefObject>::retained(callback);
}

void GUIObject::repaint() {}

IntrusivePointer<RefObject> GUIObject::event_callback_reference() const {
    return IntrusivePointer<RefObject>::retained(event_callback.get());
}

void GUIObject::set_event_callback(IntrusivePointer<RefObject> const& callback) {
    event_callback = callback;
}
}
