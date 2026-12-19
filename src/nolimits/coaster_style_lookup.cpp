#include "nolimits/coaster_style.hpp"

#include "engine/allege.hpp"
#include "engine/job_state.hpp"
#include "engine/mutex.hpp"
#include "nolimits/arrow_4d_coaster_style.hpp"
#include "nolimits/arrow_suspended_coaster_style.hpp"
#include "nolimits/band_m_dive_coaster_style.hpp"
#include "nolimits/band_m_floorless_coaster_style.hpp"
#include "nolimits/band_m_flyer_coaster_style.hpp"
#include "nolimits/band_m_hyper_coaster_style.hpp"
#include "nolimits/band_m_hyper_v_coaster_style.hpp"
#include "nolimits/band_m_hyper_v_scoops_coaster_style.hpp"
#include "nolimits/band_m_inverted_coaster_style.hpp"
#include "nolimits/band_m_sitdown_coaster_style.hpp"
#include "nolimits/band_m_standup_coaster_style.hpp"
#include "nolimits/band_m_wing_coaster_style.hpp"
#include "nolimits/bts_spike_dragster_coaster_style.hpp"
#include "nolimits/bts_spike_vertical_coaster_style.hpp"
#include "nolimits/corkscrew_coaster_style.hpp"
#include "nolimits/gci_wooden_coaster_style.hpp"
#include "nolimits/gerstlauer_airtime_coaster_style.hpp"
#include "nolimits/gerstlauer_bobsled_coaster_style.hpp"
#include "nolimits/gerstlauer_euro_fighter1_style.hpp"
#include "nolimits/gerstlauer_euro_fighter2_style.hpp"
#include "nolimits/gerstlauer_euro_fighter3_style.hpp"
#include "nolimits/gerstlauer_family_coaster_style.hpp"
#include "nolimits/gerstlauer_iic_coaster_style.hpp"
#include "nolimits/gerstlauer_infinity2_coaster_style.hpp"
#include "nolimits/gerstlauer_infinity_coaster_style.hpp"
#include "nolimits/gerstlauer_spinning_coaster_style.hpp"
#include "nolimits/gravity_group_timberliner_coaster_style.hpp"
#include "nolimits/intamin_hyper_coaster_style.hpp"
#include "nolimits/intamin_impulse_coaster_style.hpp"
#include "nolimits/intamin_new_gen_launch_coaster_style.hpp"
#include "nolimits/intamin_rocket_coaster_style.hpp"
#include "nolimits/mack_launch_coaster_style.hpp"
#include "nolimits/mack_stryker_coaster_style.hpp"
#include "nolimits/mack_xtreme_spinner_coaster_style.hpp"
#include "nolimits/maurer_s_wing_coaster_style.hpp"
#include "nolimits/maurer_spinning_coaster_style.hpp"
#include "nolimits/maurer_x_car_coaster_style.hpp"
#include "nolimits/maurer_x_car_evolution_chain_coaster_style.hpp"
#include "nolimits/maurer_x_car_evolution_coaster_style.hpp"
#include "nolimits/maurer_x_train_coaster_style.hpp"
#include "nolimits/monorail_large_coaster_style.hpp"
#include "nolimits/monorail_small_coaster_style.hpp"
#include "nolimits/morgan_wooden_coaster_style.hpp"
#include "nolimits/mountain_innovations_rollbob_coaster_style.hpp"
#include "nolimits/premier_coaster_style.hpp"
#include "nolimits/ptc2_wooden_coaster_style.hpp"
#include "nolimits/ptc3_wooden_coaster_style.hpp"
#include "nolimits/rmc_coaster_style.hpp"
#include "nolimits/scenic_railroad_coaster_style.hpp"
#include "nolimits/schwarzkopf_classic_looping_coaster_style.hpp"
#include "nolimits/schwarzkopf_modern_looping_coaster_style.hpp"
#include "nolimits/vekoma_face2_face_coaster_style.hpp"
#include "nolimits/vekoma_flying_dutchman_coaster_style.hpp"
#include "nolimits/vekoma_junior_coaster_style.hpp"
#include "nolimits/vekoma_minetrain_coaster_style.hpp"
#include "nolimits/vekoma_minetrain_wo_loco_coaster_style.hpp"
#include "nolimits/vekoma_mk1101_coaster_style.hpp"
#include "nolimits/vekoma_mk1101_v2_coaster_style.hpp"
#include "nolimits/vekoma_mk1102_coaster_style.hpp"
#include "nolimits/vekoma_mk1103_coaster_style.hpp"
#include "nolimits/vekoma_mk1311_coaster_style.hpp"
#include "nolimits/vekoma_mk711_coaster_style.hpp"
#include "nolimits/vekoma_mk711_launch_coaster_style.hpp"
#include "nolimits/vekoma_mk906_coaster_style.hpp"
#include "nolimits/vekoma_mk911_coaster_style.hpp"
#include "nolimits/vekoma_mk913_coaster_style.hpp"
#include "nolimits/vekoma_motorbike_coaster_style.hpp"
#include "nolimits/vekoma_sfc2_coaster_style.hpp"
#include "nolimits/vekoma_slc_coaster_style.hpp"
#include "nolimits/zamperla_junior_coaster_style.hpp"
#include "nolimits/zamperla_moto_gp_coaster_style.hpp"
#include "nolimits/zamperla_spinning_coaster_style.hpp"
#include "nolimits/zamperla_thunderbolt_coaster_style.hpp"
#include "nolimits/zierer_elevated_seating_coaster_style.hpp"
#include "nolimits/zierer_force_coaster_style.hpp"
#include "nolimits/zierer_tower_coaster_style.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
struct CoasterStyleSeed {
    CoasterStyleId style_id = CoasterStyleId::schwarzkopf_classic_looping;
    TrackStyleId default_track_style_id = TrackStyleId::schwarzkopf_classic;
    TrainBuilderType train_type = TrainBuilderType::unset;
    bool optional_style_file = false;
    bool style_variant = false;
};

template <typename Style>
std::shared_ptr<CoasterStyle> make_coaster_style(CoasterStyleSeed const& seed) {
    auto style = std::make_shared<Style>(seed.style_id, seed.default_track_style_id, seed.train_type, seed.optional_style_file);
    style->style_variant = seed.style_variant;
    return style;
}

std::shared_ptr<CoasterStyle> create_coaster_style(CoasterStyleId style_id) {
    switch (style_id) {
    case CoasterStyleId::vekoma_mk1101_v2_no_logo:
        return make_coaster_style<VekomaMK1101_V2_CoasterStyle>({
            .style_id = CoasterStyleId::vekoma_mk1101_v2_no_logo,
            .default_track_style_id = TrackStyleId::vekoma_mk1101_v2,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = true,
            .style_variant = true,
        });
    case CoasterStyleId::vekoma_mk1101_v2:
        return make_coaster_style<VekomaMK1101_V2_CoasterStyle>({
            .style_id = CoasterStyleId::vekoma_mk1101_v2,
            .default_track_style_id = TrackStyleId::vekoma_mk1101_v2,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = true,
        });
    case CoasterStyleId::schwarzkopf_classic_looping:
        return make_coaster_style<SchwarzkopfClassicLoopingCoasterStyle>({
            .style_id = CoasterStyleId::schwarzkopf_classic_looping,
            .default_track_style_id = TrackStyleId::schwarzkopf_classic,
            .train_type = TrainBuilderType::type_one,
            .optional_style_file = false,
        });
    case CoasterStyleId::corkscrew:
        return make_coaster_style<CorkscrewCoasterStyle>({
            .style_id = CoasterStyleId::corkscrew,
            .default_track_style_id = TrackStyleId::corkscrew,
            .train_type = TrainBuilderType::simple_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::vekoma_slc:
        return make_coaster_style<VekomaSLCCoasterStyle>({
            .style_id = CoasterStyleId::vekoma_slc,
            .default_track_style_id = TrackStyleId::vekoma_slc,
            .train_type = TrainBuilderType::simple_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::band_m_sitdown:
        return make_coaster_style<BandMSitdownCoasterStyle>({
            .style_id = CoasterStyleId::band_m_sitdown,
            .default_track_style_id = TrackStyleId::band_m_sitdown,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::band_m_inverted:
        return make_coaster_style<BandMInvertedCoasterStyle>({
            .style_id = CoasterStyleId::band_m_inverted,
            .default_track_style_id = TrackStyleId::band_m_inverted,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::intamin_hyper:
        return make_coaster_style<IntaminHyperCoasterStyle>({
            .style_id = CoasterStyleId::intamin_hyper,
            .default_track_style_id = TrackStyleId::intamin_hyper,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::band_m_floorless:
        return make_coaster_style<BandMFloorlessCoasterStyle>({
            .style_id = CoasterStyleId::band_m_floorless,
            .default_track_style_id = TrackStyleId::band_m_sitdown,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::band_m_standup:
        return make_coaster_style<BandMStandupCoasterStyle>({
            .style_id = CoasterStyleId::band_m_standup,
            .default_track_style_id = TrackStyleId::band_m_sitdown,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::band_m_hyper:
        return make_coaster_style<BandMHyperCoasterStyle>({
            .style_id = CoasterStyleId::band_m_hyper,
            .default_track_style_id = TrackStyleId::band_m_sitdown,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::gci_wooden:
        return make_coaster_style<GCIWoodenCoasterStyle>({
            .style_id = CoasterStyleId::gci_wooden,
            .default_track_style_id = TrackStyleId::wooden_gci,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = false,
        });
    case CoasterStyleId::ptc2_wooden:
        return make_coaster_style<PTC2WoodenCoasterStyle>({
            .style_id = CoasterStyleId::ptc2_wooden,
            .default_track_style_id = TrackStyleId::wooden_ptc,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = false,
        });
    case CoasterStyleId::ptc3_wooden:
        return make_coaster_style<PTC3WoodenCoasterStyle>({
            .style_id = CoasterStyleId::ptc3_wooden,
            .default_track_style_id = TrackStyleId::wooden_ptc,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = false,
        });
    case CoasterStyleId::morgan_wooden:
        return make_coaster_style<MorganWoodenCoasterStyle>({
            .style_id = CoasterStyleId::morgan_wooden,
            .default_track_style_id = TrackStyleId::wooden_ptc,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = false,
        });
    case CoasterStyleId::premier:
        return make_coaster_style<PremierCoasterStyle>({
            .style_id = CoasterStyleId::premier,
            .default_track_style_id = TrackStyleId::premier,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = false,
        });
    case CoasterStyleId::vekoma_face2_face:
        return make_coaster_style<VekomaFace2FaceCoasterStyle>({
            .style_id = CoasterStyleId::vekoma_face2_face,
            .default_track_style_id = TrackStyleId::vekoma_slc,
            .train_type = TrainBuilderType::type_four,
            .optional_style_file = false,
        });
    case CoasterStyleId::intamin_impulse:
        return make_coaster_style<IntaminImpulseCoasterStyle>({
            .style_id = CoasterStyleId::intamin_impulse,
            .default_track_style_id = TrackStyleId::intamin_impulse,
            .train_type = TrainBuilderType::type_four,
            .optional_style_file = false,
        });
    case CoasterStyleId::arrow_suspended:
        return make_coaster_style<ArrowSuspendedCoasterStyle>({
            .style_id = CoasterStyleId::arrow_suspended,
            .default_track_style_id = TrackStyleId::arrow_suspended,
            .train_type = TrainBuilderType::type_one,
            .optional_style_file = false,
        });
    case CoasterStyleId::vekoma_junior:
        return make_coaster_style<VekomaJuniorCoasterStyle>({
            .style_id = CoasterStyleId::vekoma_junior,
            .default_track_style_id = TrackStyleId::vekoma_mk700,
            .train_type = TrainBuilderType::type_one,
            .optional_style_file = true,
        });
    case CoasterStyleId::vekoma_flying_dutchman:
        return make_coaster_style<VekomaFlyingDutchmanCoasterStyle>({
            .style_id = CoasterStyleId::vekoma_flying_dutchman,
            .default_track_style_id = TrackStyleId::vekoma_flyer,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::maurer_spinning:
        return make_coaster_style<MaurerSpinningCoasterStyle>({
            .style_id = CoasterStyleId::maurer_spinning,
            .default_track_style_id = TrackStyleId::maurer_spinning,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = false,
        });
    case CoasterStyleId::band_m_dive:
        return make_coaster_style<BandMDiveCoasterStyle>({
            .style_id = CoasterStyleId::band_m_dive,
            .default_track_style_id = TrackStyleId::band_m_dive,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
            .style_variant = true,
        });
    case CoasterStyleId::arrow_4d:
        return make_coaster_style<Arrow4DCoasterStyle>({
            .style_id = CoasterStyleId::arrow_4d,
            .default_track_style_id = TrackStyleId::arrow_4d,
            .train_type = TrainBuilderType::type_four,
            .optional_style_file = false,
        });
    case CoasterStyleId::band_m_flyer:
        return make_coaster_style<BandMFlyerCoasterStyle>({
            .style_id = CoasterStyleId::band_m_flyer,
            .default_track_style_id = TrackStyleId::band_m_flyer,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::band_m_dive_without_scoops:
        return make_coaster_style<BandMDiveCoasterStyle>({
            .style_id = CoasterStyleId::band_m_dive_without_scoops,
            .default_track_style_id = TrackStyleId::band_m_dive,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::intamin_rocket:
        return make_coaster_style<IntaminRocketCoasterStyle>({
            .style_id = CoasterStyleId::intamin_rocket,
            .default_track_style_id = TrackStyleId::intamin_rocket,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::vekoma_minetrain_without_locomotive:
        return make_coaster_style<VekomaMinetrainWOLocoCoasterStyle>({
            .style_id = CoasterStyleId::vekoma_minetrain_without_locomotive,
            .default_track_style_id = TrackStyleId::vekoma_minetrain,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = false,
        });
    case CoasterStyleId::vekoma_minetrain:
        return make_coaster_style<VekomaMinetrainCoasterStyle>({
            .style_id = CoasterStyleId::vekoma_minetrain,
            .default_track_style_id = TrackStyleId::vekoma_minetrain,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = false,
        });
    case CoasterStyleId::gerstlauer_euro_fighter_1:
        return make_coaster_style<GerstlauerEuroFighter1Style>({
            .style_id = CoasterStyleId::gerstlauer_euro_fighter_1,
            .default_track_style_id = TrackStyleId::gerstlauer_1200,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::vekoma_motorbike:
        return make_coaster_style<VekomaMotorbikeCoasterStyle>({
            .style_id = CoasterStyleId::vekoma_motorbike,
            .default_track_style_id = TrackStyleId::vekoma_mk900,
            .train_type = TrainBuilderType::type_four,
            .optional_style_file = false,
        });
    case CoasterStyleId::gerstlauer_bobsled:
        return make_coaster_style<GerstlauerBobsledCoasterStyle>({
            .style_id = CoasterStyleId::gerstlauer_bobsled,
            .default_track_style_id = TrackStyleId::gerstlauer_800_standard,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = false,
        });
    case CoasterStyleId::gerstlauer_spinning:
        return make_coaster_style<GerstlauerSpinningCoasterStyle>({
            .style_id = CoasterStyleId::gerstlauer_spinning,
            .default_track_style_id = TrackStyleId::gerstlauer_800_standard,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = false,
        });
    case CoasterStyleId::zamperla_moto_gp:
        return make_coaster_style<ZamperlaMotoGPCoasterStyle>({
            .style_id = CoasterStyleId::zamperla_moto_gp,
            .default_track_style_id = TrackStyleId::zamperla_moto_gp,
            .train_type = TrainBuilderType::type_four,
            .optional_style_file = true,
        });
    case CoasterStyleId::gerstlauer_euro_fighter_2:
        return make_coaster_style<GerstlauerEuroFighter2Style>({
            .style_id = CoasterStyleId::gerstlauer_euro_fighter_2,
            .default_track_style_id = TrackStyleId::gerstlauer_1200,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::schwarzkopf_modern_looping:
        return make_coaster_style<SchwarzkopfModernLoopingCoasterStyle>({
            .style_id = CoasterStyleId::schwarzkopf_modern_looping,
            .default_track_style_id = TrackStyleId::schwarzkopf_modern,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::maurer_x_car:
        return make_coaster_style<MaurerXCarCoasterStyle>({
            .style_id = CoasterStyleId::maurer_x_car,
            .default_track_style_id = TrackStyleId::maurer_x_car,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = false,
        });
    case CoasterStyleId::vekoma_sfc2:
        return make_coaster_style<VekomaSFC2CoasterStyle>({
            .style_id = CoasterStyleId::vekoma_sfc2,
            .default_track_style_id = TrackStyleId::vekoma_sfc2,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = true,
        });
    case CoasterStyleId::zamperla_spinning:
        return make_coaster_style<ZamperlaSpinningCoasterStyle>({
            .style_id = CoasterStyleId::zamperla_spinning,
            .default_track_style_id = TrackStyleId::zamperla_spinning_800,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = false,
        });
    case CoasterStyleId::mack_launch:
        return make_coaster_style<MackLaunchCoasterStyle>({
            .style_id = CoasterStyleId::mack_launch,
            .default_track_style_id = TrackStyleId::mack_launch,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::band_m_hyper_v:
        return make_coaster_style<BandMHyperVCoasterStyle>({
            .style_id = CoasterStyleId::band_m_hyper_v,
            .default_track_style_id = TrackStyleId::band_m_sitdown,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::band_m_hyper_v_scoops:
        return make_coaster_style<BandMHyperVScoopsCoasterStyle>({
            .style_id = CoasterStyleId::band_m_hyper_v_scoops,
            .default_track_style_id = TrackStyleId::band_m_sitdown,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::gravity_group_timberliner:
        return make_coaster_style<GravityGroupTimberlinerCoasterStyle>({
            .style_id = CoasterStyleId::gravity_group_timberliner,
            .default_track_style_id = TrackStyleId::wooden_timberliner,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = false,
        });
    case CoasterStyleId::maurer_x_train:
        return make_coaster_style<MaurerXTrainCoasterStyle>({
            .style_id = CoasterStyleId::maurer_x_train,
            .default_track_style_id = TrackStyleId::maurer_x_train,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = true,
        });
    case CoasterStyleId::gerstlauer_infinity:
        return make_coaster_style<GerstlauerInfinityCoasterStyle>({
            .style_id = CoasterStyleId::gerstlauer_infinity,
            .default_track_style_id = TrackStyleId::gerstlauer_1200_infinity,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::gerstlauer_infinity_2:
        return make_coaster_style<GerstlauerInfinity2CoasterStyle>({
            .style_id = CoasterStyleId::gerstlauer_infinity_2,
            .default_track_style_id = TrackStyleId::gerstlauer_1200_infinity,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::gerstlauer_family:
        return make_coaster_style<GerstlauerFamilyCoasterStyle>({
            .style_id = CoasterStyleId::gerstlauer_family,
            .default_track_style_id = TrackStyleId::gerstlauer_800_family,
            .train_type = TrainBuilderType::type_one,
            .optional_style_file = true,
        });
    case CoasterStyleId::band_m_wing:
        return make_coaster_style<BandMWingCoasterStyle>({
            .style_id = CoasterStyleId::band_m_wing,
            .default_track_style_id = TrackStyleId::band_m_wing,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = false,
        });
    case CoasterStyleId::maurer_x_car_evolution:
        return make_coaster_style<MaurerXCarEvolutionCoasterStyle>({
            .style_id = CoasterStyleId::maurer_x_car_evolution,
            .default_track_style_id = TrackStyleId::maurer_x_car_evolution_1000,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = true,
        });
    case CoasterStyleId::maurer_x_car_evolution_chain:
        return make_coaster_style<MaurerXCarEvolutionChainCoasterStyle>({
            .style_id = CoasterStyleId::maurer_x_car_evolution_chain,
            .default_track_style_id = TrackStyleId::maurer_x_car_evolution_1000,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = true,
        });
    case CoasterStyleId::maurer_s_wing:
        return make_coaster_style<MaurerSWingCoasterStyle>({
            .style_id = CoasterStyleId::maurer_s_wing,
            .default_track_style_id = TrackStyleId::maurer_spinning,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = true,
        });
    case CoasterStyleId::rmc:
        return make_coaster_style<RMCCoasterStyle>({
            .style_id = CoasterStyleId::rmc,
            .default_track_style_id = TrackStyleId::wooden_rmc,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = false,
        });
    case CoasterStyleId::rmc_launch:
        return make_coaster_style<RMCCoasterStyle>({
            .style_id = CoasterStyleId::rmc_launch,
            .default_track_style_id = TrackStyleId::wooden_rmc_launch,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = false,
            .style_variant = true,
        });
    case CoasterStyleId::zamperla_thunderbolt:
        return make_coaster_style<ZamperlaThunderboltCoasterStyle>({
            .style_id = CoasterStyleId::zamperla_thunderbolt,
            .default_track_style_id = TrackStyleId::zamperla_thunderbolt_1300,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = true,
        });
    case CoasterStyleId::zamperla_junior:
        return make_coaster_style<ZamperlaJuniorCoasterStyle>({
            .style_id = CoasterStyleId::zamperla_junior,
            .default_track_style_id = TrackStyleId::zamperla_junior_800,
            .train_type = TrainBuilderType::type_one,
            .optional_style_file = true,
        });
    case CoasterStyleId::bts_spike_dragster:
        return make_coaster_style<BTSSpikeDragsterCoasterStyle>({
            .style_id = CoasterStyleId::bts_spike_dragster,
            .default_track_style_id = TrackStyleId::bts_spike_dragster,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = true,
        });
    case CoasterStyleId::vekoma_mk1311:
        return make_coaster_style<VekomaMK1311CoasterStyle>({
            .style_id = CoasterStyleId::vekoma_mk1311,
            .default_track_style_id = TrackStyleId::vekoma_mk1300,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = true,
        });
    case CoasterStyleId::vekoma_mk906:
        return make_coaster_style<VekomaMK906CoasterStyle>({
            .style_id = CoasterStyleId::vekoma_mk906,
            .default_track_style_id = TrackStyleId::vekoma_mk906,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = true,
        });
    case CoasterStyleId::vekoma_mk1101:
        return make_coaster_style<VekomaMK1101CoasterStyle>({
            .style_id = CoasterStyleId::vekoma_mk1101,
            .default_track_style_id = TrackStyleId::vekoma_mk1101,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = true,
        });
    case CoasterStyleId::scenic_railroad:
        return make_coaster_style<ScenicRailroadCoasterStyle>({
            .style_id = CoasterStyleId::scenic_railroad,
            .default_track_style_id = TrackStyleId::railroad,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = true,
        });
    case CoasterStyleId::vekoma_mk1102:
        return make_coaster_style<VekomaMK1102CoasterStyle>({
            .style_id = CoasterStyleId::vekoma_mk1102,
            .default_track_style_id = TrackStyleId::vekoma_mk1102,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = true,
        });
    case CoasterStyleId::bts_spike_vertical:
        return make_coaster_style<BTSSpikeVerticalCoasterStyle>({
            .style_id = CoasterStyleId::bts_spike_vertical,
            .default_track_style_id = TrackStyleId::bts_spike_vertical,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = true,
        });
    case CoasterStyleId::vekoma_mk711:
        return make_coaster_style<VekomaMK711CoasterStyle>({
            .style_id = CoasterStyleId::vekoma_mk711,
            .default_track_style_id = TrackStyleId::vekoma_mk711,
            .train_type = TrainBuilderType::type_one,
            .optional_style_file = true,
        });
    case CoasterStyleId::vekoma_mk911:
        return make_coaster_style<VekomaMK911CoasterStyle>({
            .style_id = CoasterStyleId::vekoma_mk911,
            .default_track_style_id = TrackStyleId::vekoma_mk911,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = true,
        });
    case CoasterStyleId::monorail_small:
        return make_coaster_style<MonorailSmallCoasterStyle>({
            .style_id = CoasterStyleId::monorail_small,
            .default_track_style_id = TrackStyleId::monorail_mack_small,
            .train_type = TrainBuilderType::type_four,
            .optional_style_file = true,
        });
    case CoasterStyleId::monorail_large:
        return make_coaster_style<MonorailLargeCoasterStyle>({
            .style_id = CoasterStyleId::monorail_large,
            .default_track_style_id = TrackStyleId::monorail_von_roll_mr2,
            .train_type = TrainBuilderType::type_four,
            .optional_style_file = true,
        });
    case CoasterStyleId::zierer_tower:
        return make_coaster_style<ZiererTowerCoasterStyle>({
            .style_id = CoasterStyleId::zierer_tower,
            .default_track_style_id = TrackStyleId::zierer_tower_1200,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = true,
        });
    case CoasterStyleId::zierer_elevated_seating:
        return make_coaster_style<ZiererElevatedSeatingCoasterStyle>({
            .style_id = CoasterStyleId::zierer_elevated_seating,
            .default_track_style_id = TrackStyleId::zierer_esc_900,
            .train_type = TrainBuilderType::type_one,
            .optional_style_file = true,
        });
    case CoasterStyleId::zierer_force:
        return make_coaster_style<ZiererForceCoasterStyle>({
            .style_id = CoasterStyleId::zierer_force,
            .default_track_style_id = TrackStyleId::zierer_force_700,
            .train_type = TrainBuilderType::type_one,
            .optional_style_file = true,
        });
    case CoasterStyleId::vekoma_mk913:
        return make_coaster_style<VekomaMK913CoasterStyle>({
            .style_id = CoasterStyleId::vekoma_mk913,
            .default_track_style_id = TrackStyleId::vekoma_mk913,
            .train_type = TrainBuilderType::type_four,
            .optional_style_file = true,
        });
    case CoasterStyleId::gerstlauer_iic:
        return make_coaster_style<GerstlauerIICCoasterStyle>({
            .style_id = CoasterStyleId::gerstlauer_iic,
            .default_track_style_id = TrackStyleId::gerstlauer_iic,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = true,
        });
    case CoasterStyleId::mountain_innovations_rollbob:
        return make_coaster_style<MountainInnovationsRollbobCoasterStyle>({
            .style_id = CoasterStyleId::mountain_innovations_rollbob,
            .default_track_style_id = TrackStyleId::mountain_innovations_rollbob,
            .train_type = TrainBuilderType::type_one,
            .optional_style_file = true,
        });
    case CoasterStyleId::vekoma_mk711_launch:
        return make_coaster_style<VekomaMK711LaunchCoasterStyle>({
            .style_id = CoasterStyleId::vekoma_mk711_launch,
            .default_track_style_id = TrackStyleId::vekoma_mk711_launch,
            .train_type = TrainBuilderType::type_one,
            .optional_style_file = true,
        });
    case CoasterStyleId::vekoma_mk1103:
        return make_coaster_style<VekomaMK1103CoasterStyle>({
            .style_id = CoasterStyleId::vekoma_mk1103,
            .default_track_style_id = TrackStyleId::vekoma_mk1103,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = true,
        });
    case CoasterStyleId::gerstlauer_airtime:
        return make_coaster_style<GerstlauerAirtimeCoasterStyle>({
            .style_id = CoasterStyleId::gerstlauer_airtime,
            .default_track_style_id = TrackStyleId::gerstlauer_airtime,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = true,
        });
    case CoasterStyleId::mack_stryker:
        return make_coaster_style<MackStrykerCoasterStyle>({
            .style_id = CoasterStyleId::mack_stryker,
            .default_track_style_id = TrackStyleId::mack_stryker,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = true,
        });
    case CoasterStyleId::mack_xtreme_spinner:
        return make_coaster_style<MackXtremeSpinnerCoasterStyle>({
            .style_id = CoasterStyleId::mack_xtreme_spinner,
            .default_track_style_id = TrackStyleId::mack_xtreme_spinner,
            .train_type = TrainBuilderType::generic,
            .optional_style_file = true,
        });
    case CoasterStyleId::intamin_new_gen_launch:
        return make_coaster_style<IntaminNewGenLaunchCoasterStyle>({
            .style_id = CoasterStyleId::intamin_new_gen_launch,
            .default_track_style_id = TrackStyleId::intamin_rocket,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = true,
        });
    case CoasterStyleId::gerstlauer_euro_fighter_3:
        return make_coaster_style<GerstlauerEuroFighter3Style>({
            .style_id = CoasterStyleId::gerstlauer_euro_fighter_3,
            .default_track_style_id = TrackStyleId::gerstlauer_1200_ef3,
            .train_type = TrainBuilderType::a_steering,
            .optional_style_file = true,
        });
    default:
        return nullptr;
    }
}

void load_created_style(std::shared_ptr<CoasterStyle>& style, std::shared_ptr<CoasterStyle>& kept) {
    engine::JobState job_state;
    style->load(job_state);
    if (style->loaded == 0) {
        std::swap(style, kept);
    }
}
}

std::shared_ptr<CoasterStyle> find_coaster_style(CoasterStyleId style_id, bool fall_back_to_default) {
    std::shared_ptr<CoasterStyle> result;
    std::shared_ptr<CoasterStyle> kept;
    std::vector<std::shared_ptr<CoasterStyle>> others;
    static engine::Mutex lock;
    static std::vector<std::weak_ptr<CoasterStyle>> cache;
    lock.acquire();
    for (auto remaining = cache.size(); remaining != 0; --remaining) {
        auto const index = remaining - 1;
        auto locked = cache[index].lock();
        if (locked == nullptr) {
            cache.erase(cache.begin() + static_cast<std::ptrdiff_t>(index));
            continue;
        }
        if (locked->style_id == style_id) {
            result = std::move(locked);
            break;
        }
        others.push_back(std::move(locked));
    }
    if (result == nullptr) {
        result = create_coaster_style(style_id);
        if (result != nullptr) {
            load_created_style(result, kept);
        }
        if (result != nullptr) {
            cache.emplace_back(result);
        }
    }
    lock.release();
    kept.reset();
    others.clear();
    if (result != nullptr || !fall_back_to_default) {
        return result;
    }
    result = find_coaster_style(CoasterStyleId::schwarzkopf_classic_looping, false);
    ASSERT(result != nullptr);
    return result;
}
}
