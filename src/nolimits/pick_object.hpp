#pragma once

#include "engine/entity.hpp"
#include "engine/frustum.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/edit_object_bounds_message.hpp"
#include "nolimits/edit_object_pick_object_message.hpp"
#include "nolimits/edit_object_visible_indices_message.hpp"
#include "nolimits/pick_change_flags.hpp"
#include "nolimits/pick_move_type.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <typeinfo>

namespace nolimits {
struct Support;
struct TrackPoint;
struct SceneObjectInstance;

struct PickObject : engine::Entity {
    PickObject() = default;
    ~PickObject() override = default;
    void const* query_interface(void const* identifier) const override;
    virtual bool pick_available(std::uint64_t index) const = 0;
    virtual void set_pick_selected(bool selected, std::uint64_t index) = 0;
    virtual bool pick_selected(std::uint64_t index) const = 0;
    virtual std::uint64_t pick_count() const = 0;
    virtual bool pick_locked() const;
    virtual PickChangeFlags modification_flags() const = 0;
    virtual engine::IntrusivePointer<engine::RefObject> create_pick_memento(std::uint64_t index, std::uint64_t argument) = 0;
    virtual bool restore_pick_memento(engine::RefObject* memento) = 0;
    virtual bool modify_pick(engine::RefObject* memento, PickMoveType type, engine::Vector3<double> const* delta) = 0;
    virtual bool supports_move_type(PickMoveType type, std::uint64_t index) const = 0;
    virtual engine::Vector3<float> pick_position(std::uint64_t index) const = 0;
    virtual engine::Matrix4x3rm<double> pick_frame(std::uint64_t index) const;
    virtual void activate_pick(std::uint64_t index);
    virtual bool describe_pick(std::int64_t index, std::string* text, double sample);
    virtual Support* pick_at(std::uint64_t index);
    virtual TrackPoint* as_track_point();
    virtual SceneObjectInstance* as_scene_object_instance();
    bool selected_support_at(std::int64_t index, Support** support);
    template <typename Memento>
    Memento* begin_pick_memento(std::uint64_t index, std::uint64_t argument);
};

inline PickObject* as_pick_object(void* object) {
    return static_cast<PickObject*>(object);
}
}
