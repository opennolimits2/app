#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/file_dialog_flag.hpp"
#include "engine/gui/directory_listing.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/button_view.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/image_proxy.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/gui/scroll_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::gui {
struct VolumeEntry {
    std::int32_t index = 0;
    FilePath path;
    std::string name;
};

enum class FileDialogMode {
    open,
    save,
    select_folder,
};
}
