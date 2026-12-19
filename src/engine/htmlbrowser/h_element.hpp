#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/htmlbrowser/h_base.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace engine::htmlbrowser {
struct HElement;

enum class ParagraphKind {
    none,
    centered,
    paragraph,
    heading_1,
    heading_2,
    heading_3,
    heading_4,
    heading_5,
    heading_6,
};

enum class SelectionPhase {
    before,
    inside,
    finished,
};

struct TextRange {
    IntrusivePointer<HElement> start_element;
    std::int32_t start = -1;
    IntrusivePointer<HElement> end_element;
    std::int32_t end = -1;
};

struct HElement : HBase {
    ~HElement() override;
    bool find_anchor(std::string const& anchor_name, std::int32_t* x, std::int32_t* y) override;
    void paint(gui::Graphics* graphics) override;
    virtual std::int32_t natural_width();
    virtual bool intersects(gui::Rect const* area);
    virtual std::int32_t character_index_at(gui::Point const* point);
    virtual std::int32_t closest_start_index(gui::Point const* point, gui::Point* best);
    virtual std::int32_t closest_end_index(gui::Point const* point, gui::Point* best);
    virtual bool clear_selection();
    virtual bool update_selection(TextRange const* range, SelectionPhase* state, std::string* text);
    virtual TextRange word_at(std::int32_t index);

    std::string name;
    bool centered = false;
    bool is_link = false;
    bool visited = false;
};
}
