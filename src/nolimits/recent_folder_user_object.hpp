#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/directory_listing.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

namespace nolimits {
struct RecentFolderUserObject : engine::RefObject {
    explicit RecentFolderUserObject(engine::FilePath const& folder);

    engine::FilePath path;
};
}
