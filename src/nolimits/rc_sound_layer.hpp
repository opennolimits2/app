#pragma once

#include "engine/background_job.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/mutex.hpp"
#include "engine/sound_load_option.hpp"
#include "engine/vector.hpp"
#include "nolimits/rc_sound_option.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct FilePath;
struct JobState;
struct SoundLayer;
struct SoundPlayHandle;

}

namespace nolimits {

struct Park;
struct RCAbstractSound;
struct RCSound;
struct SoundListener;

struct RCSoundLayer {
    struct Impl : std::enable_shared_from_this<Impl> {
        struct CommitRunnable : engine::BackgroundJob {
            Park const* park = nullptr;
            engine::Matrix4x3rm<float> orientation = {};
            engine::Vector3<float> position = {};
            engine::Vector3<float> velocity = {};
            float time_step = 0;
            bool use_environment = false;
            bool ignore_velocity = false;
            bool muted = false;
            Impl* owner = nullptr;

            explicit CommitRunnable(Impl* owning_layer);
            void run() override;
        };

        engine::SoundLayer* layer = nullptr;
        engine::Mutex mutex;
        std::vector<std::weak_ptr<RCAbstractSound>> sounds;
        std::vector<std::weak_ptr<RCAbstractSound>> ambient_sounds;
        engine::IntrusivePointer<CommitRunnable> commit_runnable;
        float environment_strength = 0;
        std::int32_t environment_index = -1;
        bool environment_changed = true;
        bool commit_pending = false;

        Impl();
        Impl(Impl const&) = delete;
        Impl& operator=(Impl const&) = delete;
        ~Impl();
        void deinitialize();
        void set_listener_environment(float strength, std::int32_t index);
        void commit(Park const* park, engine::Matrix4x3rm<float> const& orientation, engine::Vector3<float> const& position,
                    engine::Vector3<float> const& velocity, bool use_environment, bool ignore_velocity, bool muted, float time_step);
        void remove_expired_sounds();
        std::shared_ptr<RCSound> load_sound(engine::JobState* job, engine::FilePath const* path, RCSoundOption const* options, float volume, float reference_distance,
                                              float rolloff_factor);
        std::shared_ptr<RCSound> load_streamed_sound(engine::JobState* job, engine::FilePath const* path);
        std::shared_ptr<RCSound> load_ambient_sound(engine::JobState* job, engine::FilePath const* path, RCSoundOption* options, float volume,
                                                      float reference_distance, float rolloff_factor);

    private:
        static engine::SoundLoadOption sound_load_options(RCSoundOption options);
        static void mark_listener_environment_changed(std::vector<std::weak_ptr<RCAbstractSound>> const& references);
        static void erase_expired_references(std::vector<std::weak_ptr<RCAbstractSound>>& references);
        static double play_handle_duration(engine::SoundPlayHandle* handle);
        static std::size_t count_living_sounds(std::vector<std::weak_ptr<RCAbstractSound>> const& references);
        static void commit_sounds(std::vector<std::weak_ptr<RCAbstractSound>> const& references, float time_step, Park const* park,
                                  SoundListener const& listener, bool muted, engine::SoundLayer* sound_layer);
    };

    std::shared_ptr<Impl> impl;

    void commit(Park const* park, engine::Matrix4x3rm<float> const& orientation, engine::Vector3<float> const& position,
                engine::Vector3<float> const& velocity, bool use_environment, bool ignore_velocity, bool muted, float time_step);
    RCSoundLayer();
    RCSoundLayer(RCSoundLayer const&) = delete;
    RCSoundLayer& operator=(RCSoundLayer const&) = delete;
    void wait_for_commit();
    bool initialize(engine::SoundLayer* layer);
    bool deinitialize();
    std::shared_ptr<RCSound> load_sound(engine::JobState* job, engine::FilePath const* path, RCSoundOption const* options, float volume, float reference_distance,
                                          float rolloff_factor);
    std::shared_ptr<RCSound> load_ambient_sound(engine::JobState* job, engine::FilePath const* path, RCSoundOption const* options, float volume,
                                                  float reference_distance, float rolloff_factor);
    std::shared_ptr<RCSound> load_streamed_sound(engine::JobState* job, engine::FilePath const* path);
    std::shared_ptr<RCSound> load_sound_with_maximum_distance(engine::JobState* job, engine::FilePath const* path, RCSoundOption const* options, float volume,
                                                                float reference_distance, float maximum_distance);
    std::shared_ptr<RCSound> load_ambient_sound_with_maximum_distance(engine::JobState* job, engine::FilePath const* path, RCSoundOption const* options,
                                                                        float volume, float reference_distance, float maximum_distance);
    static std::unique_ptr<RCSoundLayer>& owner();
    static RCSoundLayer* instance();

private:
    static float rolloff_for_maximum_distance(float reference_distance, float maximum_distance);
};

}
