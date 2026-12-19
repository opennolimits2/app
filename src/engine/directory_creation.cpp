#include "engine/directory_creation.hpp"

#include "engine/csv_helper.hpp"
#include "engine/system.hpp"
#include "engine/text_format.hpp"

#include <cstdint>
#include <string>

namespace engine {

bool create_directory_recursive(JobState& job, FilePath const& path) {
    if (path.text[0] != '/' && path.protocol_separator() != -1) {
        job.add_error("createDirectoryRecursive: invalid path");
        return false;
    }
    FilePath component;
    auto const count = path.component_count();
    for (std::int32_t index = 0; index < count; ++index) {
        path.get_components(0, index + 1, component.text);
        if (System::path_exists(component) || System::create_directory(component)) {
            continue;
        }
        job.capture_system_error();
        std::string message;
        {
            std::string native_text;
            component.get_text(native_text);
            format_text(message, "Cannot create folder: %s", native_text.c_str());
        }
        job.add_error(message.c_str());
        return false;
    }
    return true;
}

}
