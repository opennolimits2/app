#include "engine/prog_mesh_lod_settings.hpp"

#include "engine/allege.hpp"
#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"

#include <algorithm>
#include <cstdint>

namespace engine {

namespace {

constexpr std::uint32_t COUNT_LIMIT_EXCLUSIVE = 6;

}

void ProgMeshLodSettings::shift_down(std::int64_t index) {
    auto position = index;
    auto* destination = entries.data() + index;
    do {
        ++position;
        destination[0] = destination[1];
        ++destination;
    } while (position < static_cast<std::int64_t>(count) - 1);
}

void ProgMeshLodSettings::normalize() {
    std::sort(entries.begin(), entries.begin() + count,
              [](ProgMeshLodSetting const& first, ProgMeshLodSetting const& second) { return first.distance < second.distance; });
    auto current = static_cast<std::uint32_t>(count);
    if (static_cast<std::int32_t>(current) >= 2) {
        auto running = entries[0].relative_collapse;
        for (std::int64_t index = 1; index != static_cast<std::int64_t>(current); ++index) {
            auto value = entries[index].relative_collapse;
            if (value < running) {
                entries[index].relative_collapse = running;
                value = running;
            }
            running = value;
        }
        auto position = static_cast<std::int64_t>(current);
        while (true) {
            auto const index = static_cast<std::uint32_t>(position - 1);
            if (entries[index].distance == entries[static_cast<std::uint32_t>(position) - 2].distance) {
                ASSERT(current < COUNT_LIMIT_EXCLUSIVE);
                if (current > index) {
                    --current;
                    if (current > index) {
                        shift_down(index);
                        current = static_cast<std::uint32_t>(count - 1);
                    }
                    count = static_cast<std::int32_t>(current);
                }
            }
            if (position <= 2) {
                break;
            }
            --position;
        }
    }
    if (static_cast<std::int32_t>(current) >= 3) {
        auto position = static_cast<std::int64_t>(current - 2);
        while (true) {
            auto const previous_position = position - 1;
            auto const middle = entries[position].relative_collapse;
            if (middle == entries[static_cast<std::uint32_t>(previous_position)].relative_collapse && middle == entries[position + 1].relative_collapse) {
                ASSERT(current < COUNT_LIMIT_EXCLUSIVE);
                if (static_cast<std::uint64_t>(position) < current) {
                    --current;
                    if (static_cast<std::uint64_t>(position) < current) {
                        shift_down(position);
                        current = static_cast<std::uint32_t>(count - 1);
                    }
                    count = static_cast<std::int32_t>(current);
                }
            }
            if (position <= 1) {
                break;
            }
            position = previous_position;
        }
    }
    if (!discrete_mode || static_cast<std::int32_t>(current - 1) <= 0) {
        return;
    }
    auto position = static_cast<std::int64_t>(current);
    while (true) {
        auto const index = static_cast<std::uint32_t>(position - 1);
        if (entries[index].relative_collapse == entries[static_cast<std::uint32_t>(position) - 2].relative_collapse) {
            ASSERT(current < COUNT_LIMIT_EXCLUSIVE);
            if (current > index) {
                --current;
                if (current > index) {
                    shift_down(index);
                    current = static_cast<std::uint32_t>(count - 1);
                }
                count = static_cast<std::int32_t>(current);
            }
        }
        if (position <= 2) {
            break;
        }
        --position;
    }
}

bool ProgMeshLodSettings::load(JobState* job_state, FilePath const* path) {
    count = 0;
    discrete_mode = true;
    for (auto& entry : entries) {
        entry.relative_collapse = 0;
        entry.distance = 0;
        entry.level = 0;
    }
    auto file = job_state->open_file(*path, false);
    if (file == nullptr) {
        return false;
    }
    XMLDocumentScope scope;
    auto error = scope.document.load(file.get());
    if (error != nullptr) {
        job_state->add_load_error(error);
        return false;
    }
    auto const* const root = scope.document.root.get();
    if (root == nullptr || root->name != "root") {
        job_state->add_path_error_formatted(*path, "no <root> tag found");
        return false;
    }
    auto const* const setup = root->find_tag_element("progmeshsetup");
    if (setup == nullptr) {
        job_state->add_path_error_formatted(*path, "no <progmeshsetup> tag found");
        return false;
    }
    auto discrete = discrete_mode;
    if (setup->get_tag_bool("discretemode", discrete)) {
        discrete_mode = discrete;
    }
    XMLTagIterator iterator;
    iterator = setup->tag_elements("lod");
    while (auto const* const element = iterator.next()) {
        double relative_collapse;
        double distance;
        if (!element->get_tag_double("relcollapse", relative_collapse)) {
            continue;
        }
        if (!element->get_tag_double("distance", distance)) {
            continue;
        }
        auto const existing = count;
        auto position = static_cast<std::int64_t>(0);
        auto found = false;
        if (existing >= 1) {
            for (; position != static_cast<std::int64_t>(static_cast<std::uint32_t>(existing)); ++position) {
                if (entries[position].distance >= distance) {
                    found = true;
                    break;
                }
            }
            if (!found && existing > 4) {
                continue;
            }
        }
        if (!found) {
            entries[existing].store(relative_collapse, distance);
            count = existing + 1;
            normalize();
            continue;
        }
        if (existing <= 4) {
            if (existing > static_cast<std::int32_t>(position)) {
                auto cursor = static_cast<std::int64_t>(existing);
                do {
                    --cursor;
                    entries[cursor + 1] = entries[cursor];
                } while (cursor > position);
                count = count + 1;
            } else {
                count = existing + 1;
            }
        }
        entries[static_cast<std::uint32_t>(position)].store(relative_collapse, distance);
        normalize();
    }
    normalize();
    return true;
}

}
