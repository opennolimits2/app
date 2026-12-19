#include "nolimits/park_file_summary.hpp"

#include "engine/chunked_file.hpp"
#include "nolimits/no_limits2_info_chunk.hpp"
#include "nolimits/no_limits2_park_file.hpp"

#include <cstddef>
#include <memory>
#include <new>

namespace nolimits {
namespace {
struct ParkFileScope {
    NoLimits2ParkFile file;

    explicit ParkFileScope(bool only_info) : file(only_info) {}

    ParkFileScope(ParkFileScope const&) = delete;
    ParkFileScope& operator=(ParkFileScope const&) = delete;

    NoLimits2ParkFile& park_file() {
        return file;
    }
};
}

bool ParkFileSummary::read(engine::File* file) {
    ParkFileScope scope{true};
    auto& park_file = scope.park_file();
    auto const error = engine::ChunkedFile::load(&park_file, file);
    if (error != nullptr) {
        return false;
    }
    auto* const info = static_cast<NoLimits2InfoChunk*>(park_file.info.get());
    if (info == nullptr) {
        return false;
    }
    engine::FilePath directory{file->path()};
    directory.reduce_to_directory();
    name = info->author;
    description = info->description;
    loading_panel_at_bottom = info->loading_panel_at_bottom;
    directory.resolve_relative(info->preview_image, preview_image_path);
    return true;
}
}
