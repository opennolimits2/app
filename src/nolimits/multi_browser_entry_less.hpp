#pragma once

#include "engine/gui/directory_listing.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/multi_browser_entry.hpp"

namespace nolimits {
struct MultiBrowserEntryLess {
    bool operator()(engine::IntrusivePointer<MultiBrowserEntry> const& left_entry, engine::IntrusivePointer<MultiBrowserEntry> const& right_entry) const;
};
}
