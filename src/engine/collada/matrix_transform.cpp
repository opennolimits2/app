#include "engine/collada/matrix_transform.hpp"

#include "engine/collada/interpreter.hpp"
#include "engine/float_classification.hpp"
#include "engine/text_format.hpp"

#include <cmath>
#include <cstddef>
#include <string>

namespace engine::collada {
MatrixTransform* MatrixTransform::as_matrix_transform() {
    return this;
}

void MatrixTransform::write_to_tag(XMLTagElement* parent) const {
    constexpr std::size_t ROW_LENGTH = 4;
    constexpr std::size_t VALUE_COUNT = 16;
    auto* const tag = parent->add_tag_element("matrix");
    if (!sid.empty()) {
        tag->add_attribute("sid", sid);
    }
    std::string text;
    for (std::size_t index = 0; index < VALUE_COUNT; ++index) {
        auto const value = values[(index % ROW_LENGTH) * ROW_LENGTH + index / ROW_LENGTH];
        if (!text.empty()) {
            text.push_back(' ');
        }
        std::string piece;
        if (std::isnan(value)) {
            piece.assign("NaN");
        } else if (is_positive_infinity(value)) {
            piece.assign("INF");
        } else if (is_negative_infinity(value)) {
            piece.assign("-INF");
        } else {
            format_text(piece, "%g", value);
        }
        text.append(piece.data(), piece.size());
    }
    tag->add_text_taking_string(text);
}
}
