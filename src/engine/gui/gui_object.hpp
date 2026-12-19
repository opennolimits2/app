#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::gui {
struct Graphics;
struct Skin;
struct SkinClass;
struct SkinStyle;
struct View;
struct Window;
struct ObjectEventData;

struct GUIObject : RefObject {
    GUIObject();
    ~GUIObject() override;

    virtual void set_enabled(bool enabled);
    virtual bool is_enabled() const;
    virtual bool press_if_enabled();
    virtual void set_disabled_message(char const* message);
    virtual bool handle_object_event(ObjectEventData const* data);
    virtual void repaint();
    virtual char const* skin_class_name() const;
    virtual void apply_skin(Skin* applied);
    virtual void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style);
    virtual bool is_in_state(std::int32_t state) const;
    virtual std::int32_t integer_property(char const* name) const;
    virtual bool string_property(char const* name, std::string* result);
    virtual Window* containing_window() const;
    virtual View* as_view();

    std::string skin_style_name;
    std::string identifier;
    IntrusivePointer<RefObject> event_callback;
    std::string text;
    std::wstring wide_text;
    std::array<std::uint8_t, 0x3> shortcut_keys{};

    void set_identifier(char const* new_identifier);
    void set_identifier_string(std::string const& new_identifier);
    bool set_text(char const* new_text);
    bool set_text_string(std::string const& new_text);
    bool has_identifier(char const* candidate) const;
    SkinStyle* skin_style() const;
    std::uint32_t color_property(char const* name) const;
    void apply_current_skin();
    void set_skin_style_name(std::string const& name);
    IntrusivePointer<RefObject> event_callback_reference() const;
    void set_event_callback(IntrusivePointer<RefObject> const& callback);
    void set_event_callback_object(RefObject* callback);
    void draw_skin(Graphics* graphics, char const* class_name);
    void format_shortcut_keys(std::string* text) const;
    void set_shortcut_keys(std::int32_t key, std::int32_t first_modifier, std::int32_t second_modifier);

};
}
