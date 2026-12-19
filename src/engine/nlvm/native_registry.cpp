#include "engine/nlvm/native_registry.hpp"

#include "engine/mutex.hpp"

#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>

namespace engine::nlvm {
namespace {
using InternedStrings = std::map<std::string, std::weak_ptr<std::string>>;

Mutex& interned_strings_mutex() {
    static Mutex mutex;
    return mutex;
}

InternedStrings& interned_strings() {
    static InternedStrings strings;
    return strings;
}

struct InternedStringStorage {
    std::string text;

    explicit InternedStringStorage(std::string&& value) : text(std::move(value)) {}

    InternedStringStorage(InternedStringStorage const&) = delete;
    InternedStringStorage& operator=(InternedStringStorage const&) = delete;

    ~InternedStringStorage() {
        auto& mutex = interned_strings_mutex();
        mutex.lock();
        auto& strings = interned_strings();
        auto const found = strings.find(text);
        if (found != strings.end() && found->second.expired()) {
            strings.erase(found);
        }
        mutex.unlock();
    }
};
}

std::shared_ptr<std::string> intern_string(char const* text) {
    std::string key(text);
    auto& mutex = interned_strings_mutex();
    mutex.lock();
    auto& weak = interned_strings()[key];
    auto result = weak.lock();
    if (!result) {
        auto storage = std::make_shared<InternedStringStorage>(std::move(key));
        result = std::shared_ptr<std::string>(storage, &storage->text);
        weak = result;
    }
    mutex.unlock();
    return result;
}

std::atomic<std::int32_t>& native_type_counter() {
    static std::atomic<std::int32_t> counter = 0;
    return counter;
}

std::uint32_t next_native_type_id() {
    return static_cast<std::uint32_t>(native_type_counter().fetch_add(1, std::memory_order_acq_rel) + 1);
}
}
