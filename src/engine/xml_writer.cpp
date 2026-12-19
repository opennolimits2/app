#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"
#include "engine/xml.hpp"

#include <string>

namespace engine {

void copy_file(JobState& job_state, FilePath const& from, FilePath const& to) {
    if (from.text == to.text) {
        return;
    }
    auto source = job_state.open_file(from, false);
    if (source == nullptr) {
        return;
    }
    auto destination = open_normal_file(to);
    if (destination == nullptr) {
        std::string text;
        to.get_text(text);
        job_state.add_error_formatted("copyFile: Invalid out file path '%s'", text.c_str());
        return;
    }
    if (!destination->copy_from(*source.get())) {
        job_state.capture_system_error();
    }
}

}
