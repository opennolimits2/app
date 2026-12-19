#include "nolimits/special_track_properties_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/basic_special_track_properties_dialog.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/special_track_properties.hpp"

#include <string>

namespace nolimits {

void SpecialTrackPropertiesDialog::edit_properties() {
    auto* const created = new BasicSpecialTrackPropertiesDialog();
    engine::IntrusivePointer<BasicSpecialTrackPropertiesDialog> const dialog_reference{created};
    created->properties.name.assign(properties.name);
    created->properties.position = properties.position;
    created->properties.rotation = properties.rotation;
    created->properties.switch_time = properties.switch_time;
    created->properties.locked = properties.locked;
    if (created->run_modal() == engine::gui::DialogResult::accepted) {
        properties.name.assign(created->properties.name);
        properties.position = created->properties.position;
        properties.rotation = created->properties.rotation;
        properties.switch_time = created->properties.switch_time;
        properties.locked = created->properties.locked;
    }
}

}
