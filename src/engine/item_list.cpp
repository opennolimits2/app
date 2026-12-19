#include "engine/item_list.hpp"

#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace engine {

bool ItemList::load(JobState& job_state, FilePath const& path, bool ignore_missing_file) {
    auto file = open_file(path);
    if (file == nullptr) {
        if (ignore_missing_file) {
            return false;
        }
        std::string text;
        path.get_text(text);
        job_state.add_error_formatted("Cannot load items, file does not exist: %s", text.c_str());
        return false;
    }
    if (ignore_missing_file && !file->exists()) {
        return false;
    }
    return load_file(job_state, file.get());
}

bool ItemList::load_file(JobState& job_state, File* file) {
    std::string text;
    items.clear();
    if (file == nullptr) {
        return false;
    }
    XMLDocument document;
    auto error = document.load(file);
    if (error != nullptr) {
        job_state.add_error_object("Cannot load properties", error);
        error.reset();
        return false;
    }
    auto const* root = document.root.get();
    if (root == nullptr) {
        return false;
    }
    auto loaded = false;
    if (root->name == "root") {
        if (auto const* list = root->find_tag_element(list_tag.c_str())) {
            auto iterator = list->tag_elements(item_tag.c_str());
            while (auto const* item = iterator.next()) {
                if (!item->get_text(text)) {
                    text.clear();
                }
                items.push_back(text);
            }
            loaded = true;
        }
    }
    error.reset();
    return loaded;
}

}
