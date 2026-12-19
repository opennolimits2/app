#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct JobState;
}

namespace nolimits {
struct NLCoaster;
struct Editor;
struct Park;
struct PasteSceneObjectPlacement;
struct SceneObjectInstance;
struct SupportTemplate;

struct EditorPathListEntry {
    engine::FilePath path;
    engine::Matrix4x3rm<float> transform;
    engine::IntrusivePointer<engine::RefObject> texture;
    bool primary = false;
};

struct EditorPathList {
    std::vector<EditorPathListEntry> entries;
    std::unique_ptr<SupportTemplate> support_template;
    engine::Matrix4x3rm<float> transform = engine::Matrix4x3rm<float>::identity();
    engine::Vector3<double> origin = {};
    bool on_terrain = false;

    EditorPathList() = default;
    EditorPathList(EditorPathList const&) = delete;
    EditorPathList& operator=(EditorPathList const&) = delete;
    ~EditorPathList();
    bool has_free_paths(NLCoaster const* coaster) const;
    bool has_connected_paths(NLCoaster const* coaster) const;
    bool query(bool* on_terrain, std::uint64_t* entry_count) const;
    void paste_with_offset(engine::JobState* job, Editor* editor, Park* park, NLCoaster* coaster, bool local, float distance);
    bool path_list_has_paths_of_kinds(NLCoaster const* coaster, std::uint32_t kind_count) const;
    void rebuild(Park* park, NLCoaster* coaster, engine::Matrix4x3rm<double> const& frame, engine::RefObject const* primary_object);
    engine::IntrusivePointer<SceneObjectInstance> paste(engine::JobState* job, Editor* editor, Park* park, engine::Vector3<float> const* position,
                                                        engine::Vector3<float> const* rotation, bool single_entry);

private:
    bool collect_entry(void* picked, engine::RefObject const* primary_object);
    engine::IntrusivePointer<SceneObjectInstance> paste_entries(engine::JobState* job, Editor* editor, Park* park,
                                                                engine::Vector3<float> const& translation, PasteSceneObjectPlacement const& placement);
};

}
