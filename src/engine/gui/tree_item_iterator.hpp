#pragma once

namespace engine::gui {
struct TreeItem;

struct TreeItemIterator {
    virtual ~TreeItemIterator() = default;
    virtual bool visit(TreeItem* item) = 0;
};
}
