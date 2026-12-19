#include "engine/xmlc_data_element.hpp"

#include <memory>
#include <string>

namespace engine {
std::unique_ptr<XMLCDataElement> XMLCDataElement::create_copied(std::string const& text) {
    return std::make_unique<XMLCDataElement>(text);
}

XMLCDataElement* XMLCDataElement::as_cdata_element() const {
    return const_cast<XMLCDataElement*>(this);
}
}
