#pragma once

namespace engine {

struct GameObject;

struct EntityMessageDelegateInterface {
    virtual ~EntityMessageDelegateInterface() = default;
    virtual bool on_entity_message(GameObject* sender, void* message) = 0;
};

}
