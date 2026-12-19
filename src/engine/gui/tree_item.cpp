#include "engine/gui/tree_item.hpp"

#include "engine/gui/tree_item_iterator.hpp"
#include "engine/ref_object.hpp"
#include "engine/wide_text.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <ranges>
#include <string>
#include <vector>

namespace engine::gui {
TreeItem::~TreeItem() = default;

void TreeItem::deselect() {
    selected = false;
    for (auto const& child : children) {
        child->deselect();
    }
}

bool TreeItem::iterate(TreeItemIterator* iterator) {
    if (!iterator->visit(this)) {
        return false;
    }
    for (auto const& child : children) {
        if (!child->iterate(iterator)) {
            return false;
        }
    }
    return true;
}

bool TreeItem::iterate_with_index(std::function<bool(TreeItem*, std::int32_t)> const& visitor, std::int32_t* index) {
    if (!visitor(this, *index)) {
        return false;
    }
    *index += 1;
    for (auto const& child : children) {
        if (!child->iterate_with_index(visitor, index)) {
            return false;
        }
    }
    return true;
}

void TreeItem::set_text(std::string const& new_text) {
    if (text.narrow == new_text) {
        return;
    }
    text.narrow = new_text;
    assign_wide_from_utf8(text.wide, text.narrow.c_str());
}

bool TreeItem::set_text_from_literal(char const* literal) {
    return text.assign(literal);
}

void TreeItem::set_user_object(RefObject* object) {
    if (user_object.get() != object) {
        user_object = IntrusivePointer<RefObject>::retained(object);
    }
}

IntrusivePointer<RefObject> TreeItem::retained_user_object() const {
    return user_object;
}

void TreeItem::add_child(TreeItem* child) {
    children.push_back(IntrusivePointer<TreeItem>::retained(child));
}

IntrusivePointer<TreeItem> TreeItem::child_at(std::int32_t index) const {
    return children[static_cast<std::size_t>(index)];
}
}
