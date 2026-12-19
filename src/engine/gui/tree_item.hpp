#pragma once

#include "engine/gui/gui_text_pair.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/tree_item_iterator.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace engine::gui {
struct TreeItem;

struct TreeItem : RefObject {
    ~TreeItem() override;

    IntrusivePointer<RefObject> user_object;
    std::vector<IntrusivePointer<TreeItem>> children;
    TextPair text;
    Rect rect;
    std::uint32_t color = 0xff000000;
    bool inherits_color = true;
    bool open = false;
    bool selected = false;
    bool has_rect = false;

    void deselect();
    bool iterate(TreeItemIterator* iterator);
    bool iterate_with_index(std::function<bool(TreeItem*, std::int32_t)> const& visitor, std::int32_t* index);
    void set_text(std::string const& new_text);
    bool set_text_from_literal(char const* literal);
    void set_user_object(RefObject* object);
    IntrusivePointer<RefObject> retained_user_object() const;
    void add_child(TreeItem* child);
    IntrusivePointer<TreeItem> child_at(std::int32_t index) const;
};
}
