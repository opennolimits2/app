#include "nolimits/script.hpp"

#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/scene_object_data.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace nolimits {
void Script::shrink_texts() {
    description.shrink_to_fit();
    preview_path.text.shrink_to_fit();
    class_path.text.shrink_to_fit();
    class_name.shrink_to_fit();
}

bool Script::parse(engine::JobState& job, engine::XMLTagElement const& element, engine::FilePath const& path) {
    std::string text;
    engine::FilePath resolved;
    engine::FilePath base_directory;
    path.get_directory(base_directory);
    description.clear();
    preview_path.clear();
    class_path.clear();
    class_name.clear();
    resources.clear();
    shared_vm = true;
    engine::XMLTagIterator iterator;
    if (auto* const description_tag = element.find_tag_element("description")) {
        description_tag->get_text(description);
    }
    if (auto* const preview_tag = element.find_tag_element("preview")) {
        if (preview_tag->get_text(text)) {
            resolved.set_text(text.c_str());
            base_directory.resolve_relative(resolved, preview_path);
        }
    }
    bool shared_vm = false;
    auto const has_shared_vm = element.get_tag_bool("sharedvm", shared_vm);
    this->shared_vm = has_shared_vm ? shared_vm : false;
    iterator = element.tag_elements("resource");
    while (auto* const tag = iterator.next()) {
        resolved.clear();
        if (tag->get_text(text)) {
            resolved.set_text(text.c_str());
            base_directory.resolve_relative(resolved, resolved);
        }
        text.clear();
        tag->get_attribute("id", text);
        if (text.empty()) {
            job.add_path_error_formatted(path, "missing id attribute for resource");
            continue;
        }
        if (resolved.text.empty()) {
            job.add_path_error_formatted(path, "empty resource path");
            continue;
        }
        resources.try_emplace(text, resolved);
    }
    iterator = element.tag_elements("attrib");
    while (auto* const tag = iterator.next()) {
        if (class_path.text.empty() && tag->get_attribute("classpath", text)) {
            std::string path_text;
            path.get_text(path_text);
            engine::add_job_warning_formatted(job, "%s: <attrib classpath=\"CLASSPATH\"/> tag is deprecated, use <classpath>CLASSPATH</classpath> instead", path_text.c_str());
            resolved.set_text(text.c_str());
            base_directory.resolve_relative(resolved, class_path);
        }
        if (class_name.empty() && tag->get_attribute("class", class_name)) {
            std::string path_text;
            path.get_text(path_text);
            engine::add_job_warning_formatted(job, "%s: <attrib class=\"CLASS\"/> tag is deprecated, use <class>CLASS</class> instead", path_text.c_str());
        }
    }
    if (auto* const classpath_tag = element.find_tag_element("classpath")) {
        if (class_path.text.empty()) {
            if (classpath_tag->get_text(text)) {
                resolved.set_text(text.c_str());
                base_directory.resolve_relative(resolved, class_path);
            } else {
                class_path.clear();
            }
        }
    }
    if (auto* const class_tag = element.find_tag_element("class")) {
        if (class_name.empty()) {
            class_tag->get_text(class_name);
        }
    }
    if (class_path.text.empty()) {
        class_path.assign(base_directory);
    }
    auto const has_class_path = !class_path.text.empty();
    if (!has_class_path) {
        job.add_error_formatted("None or empty <classpath> tag found in script, classpath cannot be detected automatically\n");
    }
    if (class_name.empty()) {
        job.add_path_error_formatted(path, "None or empty <class> tag in script");
        return false;
    }
    return has_class_path;
}

bool Script::load_file(engine::JobState* job, engine::FilePath const* path) {
    std::string path_text;
    engine::FilePath opened_path;
    description.clear();
    preview_path.clear();
    class_path.clear();
    class_name.clear();
    resources.clear();
    shared_vm = true;
    auto file = job->open_file(*path, false);
    if (file == nullptr) {
        return false;
    }
    opened_path.assign(file->path());
    engine::XMLDocumentScope scope;
    auto error = scope.document.load(file.get());
    if (error != nullptr) {
        job->add_load_error(error);
        return false;
    }
    auto const* const root = scope.document.root.get();
    if (root == nullptr || root->name != "root") {
        opened_path.get_text(path_text);
        job->add_error_formatted("%s: no <root> tag found", path_text.c_str());
        return false;
    }
    auto const* const script_tag = root->find_tag_element("script");
    if (script_tag == nullptr) {
        opened_path.get_text(path_text);
        job->add_error_formatted("%s: no <script> tag found", path_text.c_str());
        return false;
    }
    return parse(*job, *script_tag, opened_path);
}

void Script::save(engine::JobState&, engine::FilePath const& base_directory, engine::XMLTagElement* environment) const {
    engine::FilePath relative;
    auto* const script_element = environment->add_tag_element("script");
    if (!description.empty()) {
        script_element->add_tag_element("description")->add_text(description);
    }
    if (!preview_path.text.empty()) {
        base_directory.relative_path_via_original(preview_path, relative);
        script_element->add_tag_element("preview")->add_text(relative.text);
    }
    if (!class_path.text.empty()) {
        base_directory.relative_path_via_original(class_path, relative);
        script_element->add_tag_element("classpath")->add_text(relative.text);
    }
    if (!class_name.empty()) {
        script_element->add_tag_element("class")->add_text(class_name);
    }
    script_element->add_tag_with_bool("sharedvm", shared_vm);
    for (auto const& [identifier, resource_path] : resources) {
        auto* const resource_element = script_element->add_tag_element("resource");
        base_directory.relative_path_via_original(resource_path, relative);
        resource_element->add_text(relative.text);
        resource_element->add_attribute("id", identifier);
    }
}

bool Script::write_file(engine::JobState* job, engine::FilePath const* path) const {
    auto const file = engine::open_normal_file(*path);
    if (file == nullptr) {
        return false;
    }
    engine::FilePath directory;
    path->get_directory(directory);
    engine::XMLDocumentScope scope;
    auto& document = scope.document;
    document.latin1 = false;
    auto* const root = document.create_root("root");
    save(*job, directory, root);
    document.format("  ");
    auto error = document.save(file.get());
    auto const saved = error == nullptr;
    if (!saved) {
        job->add_error_object("Cannot save NL2Script file", error);
        error.reset();
    }
    return saved;
}
}
