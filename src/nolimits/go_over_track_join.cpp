#include "nolimits/double_curve.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_listener.hpp"
#include "nolimits/train.hpp"
#include "nolimits/units.hpp"

#include <cstddef>
#include <cstdint>
#include <new>

namespace nolimits {
namespace {
constexpr double LOW_SPEED_VOLUME = 0.01;
constexpr double CRUISING_SPEED_VOLUME = 0.7;

struct CurveStorage {
    DoubleCurve curve;
};

struct GoOverTrackJoin : TrackTriggerListener {
    void bogie_passed(NLTrackTrigger const* trigger, NLTrain* train, std::int32_t gear_index, std::int32_t, std::int32_t bogie_index,
                      std::int32_t) override {
        if (bogie_index > 0) {
            return;
        }
        auto const speed = train->speed;
        CurveStorage storage;
        storage.curve.set_key(0.0f, LOW_SPEED_VOLUME);
        storage.curve.set_key(15.0f, CRUISING_SPEED_VOLUME);
        auto const volume = static_cast<float>(storage.curve.evaluate(static_cast<float>(units::kmh(speed))));
        train->play_group_sound(const_cast<NLTrackTrigger*>(trigger), gear_index, volume, 1.0f, 0.2f);
    }
};

GoOverTrackJoin go_over_track_join;
}

TrackTriggerListener* railroad_tie_object_description() {
    return &go_over_track_join;
}
}
