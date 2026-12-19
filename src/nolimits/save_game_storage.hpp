#pragma once

#include "engine/file_path.hpp"
#include "engine/mutex.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace nolimits {
struct SaveGameStorage {
    engine::Mutex mutex;
    bool inventory_loaded = false;
    std::map<std::string, std::string> files;

    void save(std::string const& identifier, std::size_t size, std::uint8_t const* bytes);
    bool load(std::string const& identifier, std::vector<std::uint8_t>* bytes);
    void remove(std::string const& identifier);
    static bool is_uuid(std::string_view text);
    static SaveGameStorage* instance();
    static std::unique_ptr<SaveGameStorage>& instance_owner();

private:
    void load_inventory();
    void save_inventory() const;
    static std::string key(std::string const& identifier);
    static engine::FilePath directory();
};
}
