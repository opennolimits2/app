#pragma once

#include <cstddef>

namespace engine {
struct FilePermission {
    bool failed = false;
    bool missing = false;
    bool writable = false;
    bool readable = false;
    bool exists = false;
};
}
