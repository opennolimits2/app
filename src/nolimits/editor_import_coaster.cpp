#include "nolimits/editor_import_coaster.hpp"

#include "nolimits/main_application.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <string>
#include <vector>

namespace nolimits {

bool choose_existing_files(char const* title, char const* default_extension, char const* identifier, engine::FilePath const* directory, char const* filter,
                           std::vector<engine::FilePath>* chosen, engine::RefObject* loader, engine::gui::FileDialogFlag const* flags) {
    auto const combined_flags = *flags | engine::gui::FileDialogFlag::open;
    auto const result = choose_files(&combined_flags, title, default_extension, identifier, directory, filter, chosen, loader);
    return result == engine::gui::DialogResult::accepted && !chosen->empty();
}

}
