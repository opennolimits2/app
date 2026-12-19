#pragma once

namespace engine {

struct BaseObject {
    BaseObject() = default;
    BaseObject(BaseObject const&) = delete;
    BaseObject& operator=(BaseObject const&) = delete;
    virtual ~BaseObject();
    virtual bool equals(BaseObject const* other) const;
    virtual void const* query_interface(void const* identifier) const;
};

void const* base_object_interface_identifier();

}
