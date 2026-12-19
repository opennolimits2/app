#include "engine/binary_file.hpp"

#include "engine/csv_helper.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {


bool load_binary_file(JobState& job, FilePath const& path, std::vector<std::uint8_t>& bytes) {
    auto const file = job.open_file(path, false);
    if (file == nullptr) {
        return false;
    }
    auto const size = file->size();
    if (size >= INT32_MAX) {
        job.add_error("file too large");
        return false;
    }
    if (!file->open_for_reading()) {
        return false;
    }
    bytes.clear();
    bytes.resize(static_cast<std::size_t>(size));
    auto succeeded = true;
    if (size != 0 && file->read(bytes.data(), 1, static_cast<std::size_t>(size)) != static_cast<std::size_t>(size)) {
        job.capture_system_error();
        succeeded = false;
    }
    file->close();
    return succeeded;
}

}
