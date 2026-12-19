#include "nolimits/save_game_storage.hpp"

#include "engine/binary_file.hpp"
#include "engine/directory_creation.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/mutex_scope.hpp"
#include "engine/properties.hpp"
#include "nolimits/nl2sco_editor_window.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/settings.hpp"

namespace nolimits {
std::unique_ptr<SaveGameStorage>& SaveGameStorage::instance_owner() {
    static std::unique_ptr<SaveGameStorage> owner;
    return owner;
}

SaveGameStorage* SaveGameStorage::instance() {
    return instance_owner().get();
}

bool SaveGameStorage::is_uuid(std::string_view text) {
    if (text.size() != 36) {
        return false;
    }
    for (std::size_t index = 0; index < text.size(); ++index) {
        auto const character = text[index];
        if (index == 8 || index == 13 || index == 18 || index == 23) {
            if (character != '-') {
                return false;
            }
            continue;
        }
        auto const is_digit = character >= '0' && character <= '9';
        auto const is_upper_hex = character >= 'A' && character <= 'F';
        auto const is_lower_hex = character >= 'a' && character <= 'f';
        if (!is_digit && !is_upper_hex && !is_lower_hex) {
            return false;
        }
    }
    return true;
}

engine::FilePath SaveGameStorage::directory() {
    auto path = application_data_path();
    path.append_component("savegames");
    return path;
}

std::string SaveGameStorage::key(std::string const& identifier) {
    std::string file_key;
    if (park_package != nullptr) {
        file_key = park_package->package_path.text;
    } else if (rendered_park != nullptr) {
        file_key = rendered_park->park_file().text;
    }
    if (!file_key.empty() && !identifier.empty()) {
        file_key.push_back(':');
        file_key.append(identifier);
    }
    return file_key;
}

void SaveGameStorage::load_inventory() {
    if (inventory_loaded) {
        return;
    }
    engine::log_verbose("Loading inventory...\n");
    files.clear();
    auto path = directory();
    path.append_component("inventory.xml");
    if (engine::File::path_exists(path)) {
        engine::Properties inventory;
        engine::JobState job;
        auto const flags = static_cast<std::int32_t>(engine::PropertiesLoadFlag::warn_duplicates);
        if (inventory.load_without_fallback(job, path, flags)) {
            for (auto const& [file_key, file_name] : inventory.values) {
                if (!file_key.empty() && is_uuid(file_name)) {
                    files[file_key] = file_name;
                }
            }
            engine::log_verbose("inventory loaded\n");
        }
    } else {
        engine::log_verbose("inventory not loaded\n");
    }
    inventory_loaded = true;
}

void SaveGameStorage::save_inventory() const {
    engine::JobState job;
    auto path = directory();
    path.append_component("inventory.xml");
    auto folder = path;
    folder.reduce_to_directory();
    if (!engine::File::path_exists(folder)) {
        engine::create_directory_recursive(job, folder);
    }
    engine::Properties inventory;
    for (auto const& [file_key, file_name] : files) {
        inventory.set_string(file_key, file_name);
    }
    if (inventory.save(job, path, nullptr)) {
        engine::log_verbose("inventory saved\n");
    } else {
        engine::log_verbose("inventory not saved\n");
    }
}

void SaveGameStorage::save(std::string const& identifier, std::size_t size, std::uint8_t const* bytes) {
    engine::MutexScope const scope(mutex);
    load_inventory();
    auto const file_key = key(identifier);
    engine::log_verbose("Save game %s\n", file_key.c_str());
    auto path = directory();
    if (auto const stored_file = files.find(file_key); stored_file != files.end()) {
        path.append_component(stored_file->second.c_str());
    } else {
        auto const file_name = generate_unique_identifier();
        files[file_key] = file_name;
        save_inventory();
        path.append_component(file_name.c_str());
    }
    auto const file = engine::open_normal_file(path);
    if (file != nullptr && file->open_for_writing()) {
        auto const written = file->write(bytes, size, 1);
        file->close();
        if (written == 1) {
            std::string native_text;
            path.get_native_text(native_text);
            engine::log_notice("Game state saved to %s\n", native_text.c_str());
            return;
        }
    }
    engine::log_verbose("Not saved!\n");
    if (auto const stored_file = files.find(file_key); stored_file != files.end()) {
        files.erase(stored_file);
        save_inventory();
    }
}

bool SaveGameStorage::load(std::string const& identifier, std::vector<std::uint8_t>* bytes) {
    engine::MutexScope const scope(mutex);
    bytes->clear();
    load_inventory();
    auto const file_key = key(identifier);
    engine::log_verbose("Load game %s\n", file_key.c_str());
    auto const stored_file = files.find(file_key);
    if (stored_file == files.end()) {
        return false;
    }
    auto path = directory();
    path.append_component(stored_file->second.c_str());
    if (engine::File::path_exists(path)) {
        engine::JobState job;
        if (engine::load_binary_file(job, path, *bytes)) {
            std::string native_text;
            path.get_native_text(native_text);
            engine::log_notice("Game state loaded from %s\n", native_text.c_str());
            return true;
        }
        engine::File::remove_file(path);
    }
    files.erase(stored_file);
    save_inventory();
    return false;
}

void SaveGameStorage::remove(std::string const& identifier) {
    engine::MutexScope const scope(mutex);
    load_inventory();
    auto const file_key = key(identifier);
    if (file_key.empty()) {
        return;
    }
    engine::log_verbose("Delete save game %s...\n", file_key.c_str());
    auto const stored_file = files.find(file_key);
    if (stored_file == files.end()) {
        return;
    }
    auto path = directory();
    path.append_component(stored_file->second.c_str());
    if (engine::File::path_exists(path)) {
        std::string native_text;
        path.get_native_text(native_text);
        engine::log_verbose("Found and deleted: %s\n", native_text.c_str());
        engine::File::remove_file(path);
    }
    files.erase(stored_file);
    save_inventory();
}
}
