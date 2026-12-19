#include "nolimits/help_search.hpp"

#include "engine/runtime_exception.hpp"
#include "engine/system.hpp"
#include "engine/wide_text.hpp"
#include "nolimits/main_intern.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
namespace {
constexpr std::size_t MAXIMUM_ITEM_COUNT = 0xfffffffd;
}

std::uint32_t SearchIndex::add_item(engine::RefObject* item) {
    auto const previous_count = items.size();
    if (previous_count == MAXIMUM_ITEM_COUNT) {
        engine::throw_runtime_exception("Too many objects");
    }
    items.push_back(engine::IntrusivePointer<engine::RefObject>::retained(item));
    return static_cast<std::uint32_t>(previous_count + 1);
}

void SearchIndex::add_word(std::uint32_t page, std::wstring const& word) {
    if (word.empty()) {
        return;
    }
    auto lowered = word;
    engine::lowercase_wide(lowered);
    if (root == nullptr) {
        root = std::make_unique<SearchNode>();
        root->character = static_cast<std::uint32_t>(lowered.front());
    }
    root->add(page, lowered.data(), lowered.size());
}

bool SearchIndex::lookup(std::string const& word, std::vector<SearchHit>& result) const {
    result.clear();
    if (root == nullptr || word.empty()) {
        return false;
    }
    std::wstring wide;
    engine::assign_wide_from_utf8(wide, word.c_str());
    engine::lowercase_wide(wide);
    root->collect(wide.data(), wide.size(), result);
    return !result.empty();
}

bool SearchIndex::find_all(std::vector<std::string> const& words, std::vector<SearchHit>& result) const {
    result.clear();
    if (words.empty()) {
        return false;
    }
    std::vector<SearchHit> found;
    auto word_index = std::size_t{0};
    do {
        if (word_index == 0) {
            lookup(words[word_index], result);
        } else {
            lookup(words[word_index], found);
            for (auto position = result.size(); position != 0; --position) {
                auto const& hit = result[position - 1];
                auto const entry = std::find_if(found.begin(), found.end(), [&hit](SearchHit const& candidate) { return candidate.page == hit.page; });
                if (entry == found.end()) {
                    result.erase(result.begin() + static_cast<std::ptrdiff_t>(position - 1));
                } else {
                    result[position - 1].count = result[position - 1].count + entry->count;
                }
            }
        }
        ++word_index;
    } while (!result.empty() && word_index != words.size());
    return !result.empty();
}
}
