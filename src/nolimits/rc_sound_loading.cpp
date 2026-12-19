#include "nolimits/rc_sound_loading.hpp"

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "nolimits/rc_sound.hpp"

#include <string>

namespace nolimits {

void sound_path_with_extension(engine::FilePath const* path, engine::FilePath* result) {
    std::string extension;
    path->get_extension(extension);
    if (extension.empty()) {
        result->assign(*path);
        result->append(".wav");
        if (engine::File::path_exists(*result)) {
            return;
        }
        result->assign(*path);
        result->append(".ogg");
        if (engine::File::path_exists(*result)) {
            return;
        }
    }
    result->assign(*path);
}

}
