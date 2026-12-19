#include "nolimits/multi_browser_list_entry.hpp"

namespace nolimits {

MultiBrowserListEntry* as_list_entry(engine::RefObject* object) {
    return dynamic_cast<MultiBrowserListEntry*>(object);
}

}
