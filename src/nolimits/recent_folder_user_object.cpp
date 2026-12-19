#include "nolimits/recent_folder_user_object.hpp"

#include "engine/file_path.hpp"
#include "engine/job_state.hpp"

namespace nolimits {
RecentFolderUserObject::RecentFolderUserObject(engine::FilePath const& folder) : path(folder) {}
}
