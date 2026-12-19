#pragma once

#include "engine/htmlbrowser/element_position.hpp"
#include "engine/htmlbrowser/h_element.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace engine::htmlbrowser {
struct ElementPlacement {
    HElement* element = nullptr;
    gui::Point position;
};

struct HBlock;
struct HBrowser;
struct HVisibleStyle;

struct HLayoutedBlock : HBase {
    ~HLayoutedBlock() override;
    bool find_anchor(std::string const& anchor_name, std::int32_t* x, std::int32_t* y) override;
    void paint(gui::Graphics* graphics) override;
    void layout(HBlock* document, HVisibleStyle* style, HBrowser* browser, std::int32_t width, gui::Size* content_size);
    void collect_placements(std::vector<ElementPlacement>* placements, gui::Point const* offset);
    IntrusivePointer<HElement> find_link_at(gui::Point const* point);
    bool any_element_intersects(gui::Rect const* area);
    bool clear_selection();
    ElementPosition character_position_at(gui::Point const* point);
    void closest_start_position(gui::Point const* point, gui::Point* best, ElementPosition* result);
    void closest_end_position(gui::Point const* point, gui::Point* best, ElementPosition* result);
    std::int32_t link_count() const;
    void align_elements_to_bottom();
    void center_elements(std::int32_t width);

    std::vector<IntrusivePointer<HElement>> elements;
    std::vector<IntrusivePointer<HLayoutedBlock>> blocks;
    gui::Point local_point(gui::Point const& point) const;
};
}
