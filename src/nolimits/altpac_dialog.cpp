#include "nolimits/altpac_dialog.hpp"

namespace nolimits {

AltpacDialog::AltpacDialog() : impl(new AltpacDialogImpl()) {}

AltpacDialog::~AltpacDialog() {
    impl->hide();
}

void AltpacDialog::show() {
    impl->show();
}

}
