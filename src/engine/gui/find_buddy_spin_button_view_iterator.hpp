#pragma once

#include "engine/gui/view_iterator_callback.hpp"
#include "engine/intrusive_pointer.hpp"

namespace engine::gui {
struct SpinButtonView;
struct TextFieldView;
struct View;

struct FindBuddySpinButtonViewIterator : ViewIteratorCallback {
    explicit FindBuddySpinButtonViewIterator(TextFieldView* buddy_text_field);
    ~FindBuddySpinButtonViewIterator() override;

    IntrusivePointer<SpinButtonView> found_spin_button;
    IntrusivePointer<TextFieldView> text_field;

    void visit(View* view) override;
};
}
