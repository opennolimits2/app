#include "engine/nlvm/api_documentation_generator.hpp"

#include "engine/directory_creation.hpp"
#include "engine/file.hpp"
#include "engine/file_find.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/nlvm/class_file.hpp"
#include "engine/nlvm/class_file_cache.hpp"
#include "engine/nlvm/class_name_less.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nlvm_api_documentation.hpp"
#include "engine/nlvm/nlvm_references.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace engine::nlvm {
ApiDocumentationGenerator::ApiDocumentationGenerator() {
    header = "<html><body>\n";
    footer = "</body></html>\n";
}

void ApiDocumentationGenerator::write_table_header(File* file, char const* cell, char const* heading) {
    file->write_text("  <table border=\"1\" cellpadding=\"2\" width=\"100%\">\n", false);
    file->write_text("  <tr>\n", false);
    file->write_text(cell, false);
    file->write_text(heading, false);
    file->write_text("  </td>\n", false);
    file->write_text("  </tr>\n", false);
}

void ApiDocumentationGenerator::split_return_type(std::string const& descriptor, std::string& readable_type, std::string& raw_type) {
    readable_type.clear();
    raw_type.clear();
    auto const* text = descriptor.c_str();
    if (text[0] != '(') {
        return;
    }
    auto const* cursor = text + 1;
    while (true) {
        auto const character = *cursor++;
        if (character == 0) {
            return;
        }
        if (character == ')') {
            break;
        }
    }
    readable_type = readable_type_name(cursor);
    raw_type.assign(cursor);
}

void ApiDocumentationGenerator::delete_output_files(FilePath const& directory, bool remove_stub_files) {
    auto entries = find_files(directory, "*", false);
    for (auto const* entry = entries.get(); entry != nullptr; entry = entry->next.get()) {
        if (entry->type != FileFindType::directory || entry->hidden) {
            continue;
        }
        FilePath path;
        path.text = entry->path;
        delete_output_files(path, remove_stub_files);
        log_notice("Delete Folder: %s\n", path.text.c_str());
        System::remove_file(path);
    }
    entries = find_files(directory, remove_stub_files ? "*.nlvm" : "*.html", false);
    for (auto const* entry = entries.get(); entry != nullptr; entry = entry->next.get()) {
        if (entry->type == FileFindType::directory || entry->hidden) {
            continue;
        }
        FilePath path;
        path.text = entry->path;
        log_notice("Delete file: %s\n", path.text.c_str());
        System::remove_file(path);
    }
}

void ApiDocumentationGenerator::generate(std::vector<ClassSourcePath> const& roots) {
    JobState job;
    IntrusivePointer<ClassFileCache> const cache(new ClassFileCache(false));
    std::vector<IntrusivePointer<ClassFile>> classes;
    std::vector<IntrusivePointer<ClassFile>> generated;
    std::string source_name;
    std::vector<std::string> names;
    std::vector<std::string> root_names;
    for (auto const& root : roots) {
        collect_class_names(root.path, root_names);
        for (auto const& name : root_names) {
            names.push_back(name);
        }
    }
    delete_output_files(output_directory, stub_mode);
    Compiler compiler(&roots, false);
    for (auto const& name : names) {
        source_name = name;
        source_name.append(".nlvm");
        auto const compiled = compiler.compile_class(source_name, cache.get(), &generated);
        if (compiled) {
            for (auto& reference : generated) {
                auto* const class_file = reference.get();
                if (std::ranges::find_if(classes, [&](auto const& known) { return known.get() == class_file; }) != classes.end()) {
                    continue;
                }
                classes.push_back(IntrusivePointer<ClassFile>::retained(class_file));
            }
        }
        compiler.report_messages(job, application_directory());
        if (!compiled) {
            return;
        }
    }
    for (auto index = classes.size(); index != 0; --index) {
        if (classes[index - 1]->documented) {
            continue;
        }
        for (auto position = index; position < classes.size(); ++position) {
            std::swap(classes[position - 1], classes[position]);
        }
        classes.pop_back();
    }
    for (auto index = names.size(); index != 0; --index) {
        auto documented = false;
        for (auto& reference : classes) {
            auto* const class_file = reference.get();
            if (class_file->name != names[index - 1]) {
                continue;
            }
            documented = generate_class_documentation(job, class_file);
            break;
        }
        if (!documented) {
            names.erase(names.begin() + static_cast<std::ptrdiff_t>(index - 1));
        }
    }
    if (stub_mode) {
        return;
    }
    write_index(names);
    std::sort(names.begin(), names.end(), ClassNameLess{});
}
}
