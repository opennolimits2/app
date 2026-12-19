#include "engine/xml_element.hpp"

#include "engine/xml.hpp"
#include "engine/xml_text_element.hpp"
#include "engine/xmlc_data_element.hpp"

namespace engine {
XMLTagElement* XMLElement::as_tag_element() const {
    return nullptr;
}

XMLTextElement* XMLElement::as_text_element() const {
    return nullptr;
}

XMLCDataElement* XMLElement::as_cdata_element() const {
    return nullptr;
}
}
