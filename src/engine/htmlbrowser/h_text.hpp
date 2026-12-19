#pragma once

#include "engine/htmlbrowser/h_span.hpp"
#include "engine/htmlbrowser/h_visible_style.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::htmlbrowser {

struct HText : HSpan {
    HText(char const* utf8_text, HVisibleStyle* text_style);
    HText(std::wstring const& content, HVisibleStyle* text_style);
    ~HText() override;
    void paint(gui::Graphics* graphics) override;
    std::int32_t natural_width() override;
    bool intersects(gui::Rect const* area) override;
    std::int32_t character_index_at(gui::Point const* point) override;
    std::int32_t closest_start_index(gui::Point const* point, gui::Point* best) override;
    std::int32_t closest_end_index(gui::Point const* point, gui::Point* best) override;
    bool clear_selection() override;
    bool update_selection(TextRange const* range, SelectionPhase* state, std::string* selected_text) override;
    TextRange word_at(std::int32_t index) override;

    void layout_words(std::int32_t wraps_lines, std::int32_t maximum_width, std::int32_t overflow_width, std::int32_t margin,
                      std::vector<std::wstring>* lines, bool* overflowed, bool* ends_with_space);

    std::wstring text;
    IntrusivePointer<HVisibleStyle> style;
    std::int32_t cached_natural_width = 0;
    std::int32_t selection_start = -1;
    std::int32_t selection_end = -1;
    bool natural_width_cached = false;

private:
    static std::int32_t limited_length(std::wstring const& content);
    static std::int32_t clamped_index(std::int32_t index, std::int32_t length);
    static bool is_word_break(std::uint32_t character);
    static void draw_text(gui::Graphics* graphics, gui::Font const& font, bool underlined, gui::Rect const& area, std::wstring const& content);
};
}
