#include "engine/xml_tag_doubles.hpp"

#include "engine/collada/number_list.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

bool decode_tag_doubles(XMLTagElement const* tag, std::int32_t count, double* values) {
    auto const* const text = tag->text();
    if (text == nullptr) {
        return false;
    }
    std::vector<char> buffer;
    return collada::parse_doubles(text->c_str(), static_cast<std::size_t>(count), buffer, values);
}

}
