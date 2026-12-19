#include "nolimits/lua/train_binding.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/lua/simulation_mutex.hpp"
#include "nolimits/train.hpp"

#include <cstddef>
#include <mutex>

namespace nolimits::lua {

namespace {

void set_lashed_to_track(Train const& train, bool lashed) {
    std::lock_guard const lock(simulation_mutex());
    train.coaster->trains[static_cast<std::size_t>(train.index)]->control(lashed ? TrainControl::lash_to_track : TrainControl::unlash_from_track, 0);
}

}

void bind_train(sol::table types) {
    types.new_usertype<Train>("train", sol::no_constructor, "lashed_to_track", sol::writeonly_property(&set_lashed_to_track));
}

}
