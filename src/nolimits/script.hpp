#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"

#include <map>
#include <string>

namespace engine {
struct XMLTagElement;
}

namespace nolimits {
struct Script {
    std::string description;
    engine::FilePath preview_path;
    engine::FilePath class_path;
    std::string class_name;
    std::map<std::string, engine::FilePath> resources;
    bool shared_vm = true;

    void shrink_texts();
    void save(engine::JobState& job, engine::FilePath const& base_directory, engine::XMLTagElement* environment) const;
    bool parse(engine::JobState& job, engine::XMLTagElement const& element, engine::FilePath const& path);
    bool load_file(engine::JobState* job, engine::FilePath const* path);
    bool write_file(engine::JobState* job, engine::FilePath const* path) const;
};
}
