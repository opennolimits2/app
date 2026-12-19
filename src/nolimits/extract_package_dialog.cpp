#include "nolimits/extract_package_dialog.hpp"

#include "engine/file_path.hpp"
#include "nolimits/editor_base_new_dialog.hpp"
#include "nolimits/setup_dialog.hpp"

namespace nolimits {
ExtractPackageDialog::ExtractPackageDialog() : EditorBaseNewDialog(engine::FilePath("base:data/gui/editor/extractwindow.xml")) {}

char const* ExtractPackageDialog::title() const {
    return "Extract Package";
}

char const* ExtractPackageDialog::question() const {
    return "Click on Yes to extract the package in\n%s";
}
}
