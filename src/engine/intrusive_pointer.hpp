#pragma once

#include "engine/ref_object.hpp"

#include <cstddef>
#include <functional>
#include <type_traits>
#include <utility>

namespace engine {
template <typename Object>
RefObject& reference_counted_part(Object& object) {
    if constexpr (std::is_base_of_v<RefObject, Object>) {
        return object;
    } else {
        return object.ref_object;
    }
}

template <typename Object>
class IntrusivePointer {
public:
    IntrusivePointer() = default;

    explicit IntrusivePointer(Object* adopted) : object(adopted) {}

    IntrusivePointer(IntrusivePointer const& other) : object(other.object) {
        retain_if_set(object);
    }

    IntrusivePointer(IntrusivePointer&& other) noexcept : object(std::exchange(other.object, nullptr)) {}

    template <typename Derived>
        requires std::is_convertible_v<Derived*, Object*>
    IntrusivePointer(IntrusivePointer<Derived>&& other) noexcept : object(other.release_ownership()) {}

    IntrusivePointer& operator=(IntrusivePointer const& other) {
        if (object != other.object) {
            retain_if_set(other.object);
            release_counted_if_set(std::exchange(object, other.object));
        }
        return *this;
    }

    IntrusivePointer& operator=(IntrusivePointer&& other) noexcept {
        release_counted_if_set(std::exchange(object, std::exchange(other.object, nullptr)));
        return *this;
    }

    ~IntrusivePointer() {
        release_counted_if_set(object);
    }

    static IntrusivePointer retained(Object* shared) {
        retain_if_set(shared);
        return IntrusivePointer(shared);
    }

    void reset() {
        release_counted_if_set(std::exchange(object, nullptr));
    }

    void reset(Object* adopted) {
        release_counted_if_set(std::exchange(object, adopted));
    }

    Object* release_ownership() {
        return std::exchange(object, nullptr);
    }

    Object* get() const {
        return object;
    }

    Object* operator->() const {
        return object;
    }

    Object& operator*() const {
        return *object;
    }

    explicit operator bool() const {
        return object != nullptr;
    }

    bool operator==(IntrusivePointer const&) const = default;

    bool operator==(std::nullptr_t) const {
        return object == nullptr;
    }

private:
    Object* object = nullptr;

    static RefObject& counted_part(Object* shared) {
        return reference_counted_part(*const_cast<std::remove_const_t<Object>*>(shared));
    }

    static void retain_if_set(Object* shared) {
        if (shared != nullptr) {
            counted_part(shared).retain();
        }
    }

    static void release_counted_if_set(Object* shared) {
        if (shared != nullptr) {
            counted_part(shared).release();
        }
    }
};

template <typename Object>
struct AddressOrder {
    using is_transparent = void;

    bool operator()(IntrusivePointer<Object> const& left, IntrusivePointer<Object> const& right) const {
        return std::less<Object const*>{}(left.get(), right.get());
    }

    bool operator()(IntrusivePointer<Object> const& left, Object const* right) const {
        return std::less<Object const*>{}(left.get(), right);
    }

    bool operator()(Object const* left, IntrusivePointer<Object> const& right) const {
        return std::less<Object const*>{}(left, right.get());
    }
};
}
