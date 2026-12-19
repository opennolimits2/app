#include "nolimits/coaster_style_embedded_in_ref_object.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_properties_dialog.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/main.hpp"

#include <algorithm>
#include <memory>
#include <string>

namespace nolimits {
CoasterStyleEmbeddedInRefObject::CoasterStyleEmbeddedInRefObject(std::shared_ptr<CoasterStyle> const& embedded) : style(embedded) {}
}
