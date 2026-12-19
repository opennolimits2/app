#include "engine/key_name.hpp"

#include "engine/gui/gui_view_loader.hpp"
#include "engine/localization.hpp"
#include "engine/properties.hpp"
#include "engine/system.hpp"
#include "engine/utf8_encoding.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {

bool key_name(std::int32_t key, std::string* name) {
    auto const is_layout_key = key == '\'' || key == '/' || key == ';' || key == '=' || key == '[' || key == '\\' || key == ']' || key == '~';
    if (is_layout_key) {
        std::int32_t scan_code = 0;
        while (scan_code != static_cast<std::int32_t>(System::scan_code_count) && static_cast<std::int32_t>(System::translated_key(scan_code).key) != key) {
            ++scan_code;
        }
        auto const character = System::translated_key(scan_code).layout_character;
        if (character != 0) {
            Utf8Encoding encoding;
            auto const count = encoding.encode_code_point(character);
            name->clear();
            for (std::int32_t position = 0; position < count; ++position) {
                name->push_back(static_cast<char>(encoding.bytes[static_cast<std::size_t>(position)]));
            }
            if (!name->empty()) {
                return true;
            }
        }
    }
    auto const* identifier = gui::shortcut_key_identifier(static_cast<std::uint8_t>(key));
    if (identifier != nullptr) {
        auto const* properties = localization_properties.get();
        if (properties != nullptr) {
            auto const* localized = properties->find_by_name(identifier);
            if (localized != nullptr) {
                *name = *localized;
                return true;
            }
        }
    }
    name->clear();
    return false;
}

}
