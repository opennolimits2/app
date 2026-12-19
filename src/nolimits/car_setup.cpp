#include "nolimits/car_setup.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/park_write_chunks.hpp"
#include "nolimits/train_setup.hpp"

#include <string>
#include <vector>

namespace nolimits {
void CarSetup::assign_from_chunk(NoLimits2IndividualCarSetupChunk const& source) {
    path.assign(source.path);
    entries.assign(source.entries.begin(), source.entries.end());
    colors = source.colors;
}

bool CarSetup::has_setup() const {
    return colors.enabled_colors != 0 || entries.begin() != entries.end();
}

CarSetup::CarSetup() {
    clear_entries();
}

void CarSetup::reset() {
    clear_entries();
    colors = {};
}

void CarSetup::clear_entries() {
    path.clear();
    entries.clear();
}

CarSetup* CarSetup::assign(CarSetup const& other) {
    path.assign(other.path);
    entries.assign(other.entries.begin(), other.entries.end());
    colors = other.colors;
    return this;
}
}
