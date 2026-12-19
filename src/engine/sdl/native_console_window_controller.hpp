#pragma once

#include "engine/gui/font.hpp"
#include "engine/gui/gui_font_cache.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/sdl/console_text_color.hpp"
#include "engine/sdl/sdl_native_console_window.hpp"

#include <SDL3/SDL.h>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace engine::sdl {
struct NativeConsoleWindowController {
    SDL_Window* native_window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Texture* texture = nullptr;
    std::int32_t texture_width = 0;
    std::int32_t texture_height = 0;
    gui::FontCache fonts;
    IntrusivePointer<gui::Font> font;
    std::int32_t font_pixel_size = 0;
    double pixel_scale = 1.0;
    double line_height = 14.0;
    std::unordered_map<std::uint32_t, double> advances;
    std::u16string text;
    std::vector<ConsoleTextRun> runs;
    std::vector<ConsoleLineFragment> fragments;
    double layout_width = -1.0;
    double scroll_offset = 0.0;
    std::size_t selection_anchor = 0;
    ConsoleTextRange selection;
    double knob_grab_offset = 0.0;
    bool needs_layout = true;
    bool needs_display = true;
    bool selecting = false;
    bool dragging_knob = false;
    bool pointer_inside = false;
    bool focused = false;
    std::vector<std::uint32_t> pixels;

    NativeConsoleWindowController() = default;
    NativeConsoleWindowController(NativeConsoleWindowController const&) = delete;
    NativeConsoleWindowController& operator=(NativeConsoleWindowController const&) = delete;
    ~NativeConsoleWindowController();

    SDL_Window* window();
    bool is_visible() const;
    void show_window();
    void close();
    void add_text(std::u16string added, ConsoleTextColor color, bool is_warning, bool is_fatal_error, bool is_develop, bool is_debug);
    bool process_event(SDL_Event const& event);

    void replace_characters(std::size_t location, std::size_t length, std::u16string const& replacement);
    void set_text_color(ConsoleTextColor color, std::size_t location, std::size_t length);
    void scroll_range_to_visible(std::size_t location, std::size_t length);
    void display_if_needed();
    void display();

    ConsoleViewRectangle clip_rectangle() const;
    ConsoleViewRectangle knob_rectangle() const;
    bool knob_visible() const;
    double document_height() const;
    double maximum_scroll_offset() const;
    void scroll_to(double offset);
    void select(ConsoleTextRange range);
    void update_font();
    void update_layout();
    double glyph_advance(std::uint32_t code_point);
    double advance_at(std::uint32_t code_point, double pen);
    std::vector<ConsoleCharacter> fragment_characters(ConsoleLineFragment const& fragment);
    std::size_t fragment_index_at(std::size_t index) const;
    std::size_t index_at(double x, double y);
    ConsoleTextColor color_at(std::size_t index) const;
    void copy_selection() const;
    void process_window_event(SDL_WindowEvent const& event);
    void process_mouse_button(SDL_MouseButtonEvent const& event);
    void process_mouse_motion(SDL_MouseMotionEvent const& event);
    void process_key(SDL_KeyboardEvent const& key);
};
}
