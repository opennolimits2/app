#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/bogie_sample_totals.hpp"
#include "nolimits/track_position.hpp"
#include "nolimits/track_range.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

struct NLCoaster;
struct FrictionModel;
struct NLSection;

enum class BogiePhase {
    outside,
    entered,
    triggered,
    stopping,
    released,
};

struct BogieSample {
    engine::Vector3<double> last_position{};
    NLSection const* section = nullptr;
    BogiePhase phase = BogiePhase::outside;
    TrackRanges ranges;
    engine::IntrusivePointer<NLCoaster> coaster;
    FrictionModel const* friction_model = nullptr;
    engine::Vector2<double> offset{};
    double train_point_offset = 0;
    double train_offset = 0;
    double occupancy_length = 0;

    BogieSample();
    BogieSample(BogieSample&& source);
    BogieSample(BogieSample const&) = delete;
    BogieSample& operator=(BogieSample const&) = delete;
    ~BogieSample();
    void set_train_distances(double new_train_point_offset, double new_train_offset, double new_occupancy_length);
    void begin(NLTrackPos const& position, NLCoaster* new_coaster, engine::Vector2<double> const* new_offset);
    void advance(NLTrackPos const& position, BogieSampleTotals& totals, double speed);
};

}
