#include "engine/gui/html_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/system.hpp"

namespace engine::gui {

IntrusivePointer<HTMLView> create_html_view() {
    return IntrusivePointer<HTMLView>{new HTMLView()};
}

}
