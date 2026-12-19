#pragma once

#include "engine/file_path.hpp"
#include "engine/html_tag_element.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/help_browser.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <typeinfo>
#include <vector>

namespace nolimits {
struct SearchHit {
    std::uint32_t page = 0;
    std::uint32_t count = 0;
};

struct SearchNode {
    std::unique_ptr<SearchNode> next;
    std::unique_ptr<SearchNode> child;
    std::vector<SearchHit> hits;
    std::uint32_t character = 0;

    ~SearchNode();
    void add(std::uint32_t page, wchar_t const* characters, std::size_t length);
    void collect(wchar_t const* characters, std::size_t length, std::vector<SearchHit>& result) const;
};

struct SearchIndex {
    std::vector<engine::IntrusivePointer<engine::RefObject>> items;
    std::unique_ptr<SearchNode> root;

    std::uint32_t add_item(engine::RefObject* item);
    void add_word(std::uint32_t page, std::wstring const& word);
    bool lookup(std::string const& word, std::vector<SearchHit>& result) const;
    bool find_all(std::vector<std::string> const& words, std::vector<SearchHit>& result) const;
};

void tokenize_search_text(char const* text, std::vector<std::string>& words);
void list_help_files(engine::FilePath const& directory, engine::FilePath const& excluded, std::vector<engine::FilePath>& files);
void add_element_words(engine::HTMLTagElement const* element, std::uint32_t page, SearchIndex& index);
}
