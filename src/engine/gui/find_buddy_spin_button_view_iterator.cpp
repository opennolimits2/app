#include "engine/gui/find_buddy_spin_button_view_iterator.hpp"

#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/spin_button_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/intrusive_pointer.hpp"

namespace engine::gui {
FindBuddySpinButtonViewIterator::FindBuddySpinButtonViewIterator(TextFieldView* buddy_text_field)
    : text_field(IntrusivePointer<TextFieldView>::retained(buddy_text_field)) {}

FindBuddySpinButtonViewIterator::~FindBuddySpinButtonViewIterator() = default;

void FindBuddySpinButtonViewIterator::visit(View* view) {
    if (found_spin_button != nullptr) {
        return;
    }
    auto* const spin_button = view->as_spin_button_view();
    if (spin_button == nullptr) {
        return;
    }
    if (text_field->identifier != spin_button->buddy_identifier) {
        return;
    }
    if (found_spin_button.get() == spin_button) {
        return;
    }
    found_spin_button = IntrusivePointer<SpinButtonView>::retained(spin_button);
}
}
