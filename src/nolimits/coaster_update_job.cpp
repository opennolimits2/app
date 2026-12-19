#include "nolimits/coaster_update_job.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/play.hpp"

#include <cstdint>

namespace nolimits {
void CoasterUpdateJob::run(std::int32_t const& index) const {
    auto* const coaster = play->coaster_update_order[index].get();
    coaster->update_mutex.lock();
    coaster->update(time_step);
    coaster->update_mutex.unlock();
}
}
