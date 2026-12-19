#include "nolimits/script_runner.hpp"

#include "engine/file_path.hpp"
#include "nolimits/virtual_machine_environment.hpp"

namespace nolimits {

engine::FilePath virtual_machine_class_root() {
    return engine::FilePath("base:data/classes");
}

}
