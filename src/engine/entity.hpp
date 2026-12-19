#pragma once

#include "engine/ref_object.hpp"

#include <cstdint>
#include <string>

namespace engine {

struct TickEntityData;

struct Entity : RefObject {
    Entity();
    ~Entity() override;
    virtual bool handle_message(void* message);
    virtual void play_begin();
    virtual void tick(TickEntityData const* data);
    virtual void tick_in_parallel(TickEntityData const* data);
    virtual void play_end();
    virtual bool advance_level_of_detail_fade(float seconds);
    virtual bool name(std::string* name);
    virtual void unregistered();

    std::int32_t entity_id = 0;
    void register_entity();
    void unregister_entity(std::uint32_t id);

private:
    void release() override;
};

}
