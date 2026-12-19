#pragma once

#include <cstdint>

namespace engine {

inline bool fatal_error_reported = false;
void prune_expired_weak_references(bool force);
void report_error(char const* message, bool fatal);

}
