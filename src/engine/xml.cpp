#include "engine/xml.hpp"

#include "engine/log_function.hpp"
#include "engine/xml_element.hpp"
#include "engine/xml_text_element.hpp"
#include "engine/xmlc_data_element.hpp"

#include <cstddef>

namespace engine {

namespace {

void print_indentation(std::size_t depth) {
    for (auto remaining = depth; remaining != 0; --remaining) {
        log_notice("  ");
    }
}

}

void XMLTagElement::print(std::size_t depth) const {
    auto const attribute_total = attributes.size();
    print_indentation(depth);
    log_notice("Name: %s\n", name.c_str());
    print_indentation(depth);
    log_notice("Attributes: %zu\n", attribute_total);
    for (std::size_t index = 0; index != attribute_total; ++index) {
        print_indentation(depth);
        auto const* const entry = attribute(index);
        log_notice("Attr Name: %s\n", entry->name.c_str());
        print_indentation(depth);
        log_notice("Attr Value: %s\n", entry->value.c_str());
    }
    for (auto const& child : children) {
        child->print(depth + 1);
    }
}

void XMLTextElement::print(std::size_t depth) const {
    print_indentation(depth);
    log_notice("Text: %s\n", text.c_str());
}

void XMLCDataElement::print(std::size_t depth) const {
    print_indentation(depth);
    log_notice("CDATA: %s\n", text.c_str());
}

}
