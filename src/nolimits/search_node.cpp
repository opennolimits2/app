#include "nolimits/help_search.hpp"

#include "nolimits/main_intern.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace nolimits {
SearchNode::~SearchNode() {
    while (next != nullptr) {
        auto following = std::move(next->next);
        next.reset();
        next = std::move(following);
    }
    while (child != nullptr) {
        auto following = std::move(child->child);
        child.reset();
        child = std::move(following);
    }
    if (hits.data() == nullptr) {
        return;
    }
    std::vector<SearchHit>().swap(hits);
    child.reset();
    next.reset();
}

void SearchNode::add(std::uint32_t page, wchar_t const* characters, std::size_t length) {
    auto* node = this;
    while (length != 0) {
        auto const character = static_cast<std::uint32_t>(*characters);
        auto* matched = node;
        if (node->character != character) {
            matched = node->next.get();
            while (matched != nullptr && matched->character != character) {
                matched = matched->next.get();
            }
            if (matched == nullptr) {
                auto created = std::make_unique<SearchNode>();
                created->character = character;
                created->next = std::move(node->next);
                node->next = std::move(created);
                matched = node->next.get();
            }
        }
        auto const entry = std::find_if(matched->hits.begin(), matched->hits.end(), [page](SearchHit const& hit) { return hit.page == page; });
        if (entry == matched->hits.end()) {
            matched->hits.push_back({.page = page, .count = 1});
        } else {
            entry->count = entry->count + 1;
        }
        --length;
        if (length == 0) {
            return;
        }
        ++characters;
        if (matched->child == nullptr) {
            matched->child = std::make_unique<SearchNode>();
            matched->child->character = static_cast<std::uint32_t>(*characters);
        }
        node = matched->child.get();
    }
}

void SearchNode::collect(wchar_t const* characters, std::size_t length, std::vector<SearchHit>& result) const {
    auto const* node = this;
    while (length != 0) {
        auto const character = static_cast<std::uint32_t>(*characters);
        while (node != nullptr && node->character != character) {
            node = node->next.get();
        }
        if (node == nullptr) {
            return;
        }
        --length;
        if (length == 0) {
            for (auto const& posting : node->hits) {
                auto const entry =
                    std::find_if(result.begin(), result.end(), [&posting](SearchHit const& hit) { return hit.page == posting.page; });
                if (entry == result.end()) {
                    result.push_back(posting);
                } else {
                    entry->count = entry->count + posting.count;
                }
            }
            return;
        }
        node = node->child.get();
        if (node == nullptr) {
            return;
        }
        ++characters;
    }
}
}
