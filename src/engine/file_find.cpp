#include "engine/file_find.hpp"

#include "engine/allege.hpp"
#include "engine/fast_atof.hpp"
#include "engine/string_tools.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace engine {

namespace {

constexpr std::size_t DIGIT_RUN_WIDTH = 10;

void natural_sort_key(std::string const& text, std::string& key) {
    key.clear();
    auto const length = text.size();
    for (std::size_t position = 0; position < length;) {
        if (!is_digit(text[position])) {
            key.push_back(text[position]);
            ++position;
            continue;
        }
        std::size_t run = 1;
        while (is_digit(text[position + run])) {
            ++run;
        }
        if (run < DIGIT_RUN_WIDTH) {
            key.append(DIGIT_RUN_WIDTH - run, '0');
        }
        key.append(text, position, run);
        position += run;
    }
}

struct FoundEntry {
    FileFind* entry = nullptr;

    FoundEntry(FileFind* found) : entry(found) {}

    FoundEntry(FoundEntry const& other) : entry(other.entry) {}

    FoundEntry& operator=(FoundEntry const& other) {
        entry = other.entry;
        return *this;
    }
};

bool file_find_less(FoundEntry const& left, FoundEntry const& right) {
    std::string left_key;
    std::string right_key;
    natural_sort_key(left.entry->path, left_key);
    natural_sort_key(right.entry->path, right_key);
    auto const comparison = compare_case_insensitive_utf8(left_key.c_str(), right_key.c_str());
    if (comparison < 0) {
        return true;
    }
    if (comparison != 0) {
        return false;
    }
    return std::strcmp(left_key.c_str(), right_key.c_str()) < 0;
}

}

FileFind::FileFind(FileFindType type, std::string const& name, std::string const& path, std::string const& link_name)
    : path(path), name(name), link_name(link_name), type(type) {}

FileFind::~FileFind() {
    auto chain = std::move(next);
    while (chain != nullptr && std::atomic_ref{chain->reference_count}.load(std::memory_order_acquire) <= 1) {
        chain = std::move(chain->next);
    }
    ASSERT(next == nullptr);
}

void FileFind::set_link_name(char const* text) {
    link_name.assign(text);
}

void FileFind::set_next(FileFind* following) {
    if (following != next.get()) {
        next = FileFindReference::retained(following);
    }
}

FileFindReference FileFind::get_next() const {
    return next;
}

std::string const& FileFind::label() const {
    return link_name.empty() ? name : link_name;
}

FileFindReference FileFind::sort_chain() {
    std::vector<FileFindReference> found;
    auto cursor = FileFindReference::retained(this);
    while (cursor.get() != nullptr) {
        found.push_back(FileFindReference::retained(cursor.get()));
        cursor = cursor->next;
    }
    for (auto& reference : found) {
        reference->next.reset();
    }
    std::vector<FoundEntry> order;
    for (auto& reference : found) {
        order.emplace_back(reference.get());
    }
    std::sort(order.begin(), order.end(), file_find_less);
    for (std::size_t index = 0; index + 1 < order.size(); ++index) {
        order[index].entry->set_next(order[index + 1].entry);
    }
    return FileFindReference::retained(order.front().entry);
}

}
