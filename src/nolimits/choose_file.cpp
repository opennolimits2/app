#include "nolimits/multi_browser.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {

bool choose_file(char const* title, char const* default_extension, char const* identifier, engine::FilePath const* directory, char const* filter,
                 engine::FilePath* result, engine::RefObject* loader) {
    std::vector<engine::FilePath> chosen;
    engine::gui::FileDialogFlag const flags{};
    auto const answer = choose_files(&flags, title, default_extension, identifier, directory, filter, &chosen, loader);
    if (answer != engine::gui::DialogResult::accepted) {
        return false;
    }
    if (chosen.empty()) {
        return false;
    }
    result->assign(chosen.front());
    return true;
}

}
