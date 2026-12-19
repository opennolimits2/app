#pragma once

#include "engine/file.hpp"
#include "engine/file_path.hpp"

namespace engine::zipfile {
struct CaseSensitiveOrder {
    bool operator()(FilePath const& left, FilePath const& right) const;
};
}
