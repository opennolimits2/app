#include "engine/nlvm/class_file_cache.hpp"

#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/class_file.hpp"
#include "engine/text_format.hpp"
#include "engine/nlvm/class_name.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine::nlvm {

namespace {


bool is_same_class_file(ClassFile const& file, std::string const& name, ClassSourcePath const& root) {
    return file.name == name && file.first_path_is_class_root == root.is_class_root && file.first_path == root.path.text;
}

ClassFile* find_class_file(std::vector<IntrusivePointer<ClassFile>> const& files, std::string const& name, ClassSourcePath const& root) {
    for (auto const& candidate : files) {
        if (is_same_class_file(*candidate.get(), name, root)) {
            return candidate.get();
        }
    }
    return nullptr;
}

bool contains(std::vector<IntrusivePointer<ClassFile>> const& files, ClassFile const* file) {
    for (auto const& entry : files) {
        if (entry.get() == file) {
            return true;
        }
    }
    return false;
}

}

ClassFileCache::ClassFileCache(bool create_lock) {
    if (create_lock) {
        lock = std::make_unique<ReadWriteLock>();
    }
}

ClassFileCache::~ClassFileCache() = default;

ClassFile* ClassFileCache::find(ClassSourcePath const* source, FilePath const* second) const {
    return find_by_paths(source->path.text, source->is_class_root, second->text);
}

ClassFile* ClassFileCache::find_by_paths(std::string const& first_path, bool first_path_is_class_root, std::string const& second_path) const {
    for (auto const& candidate : files) {
        auto* const file = candidate.get();
        if (file->second_path != second_path) {
            continue;
        }
        if (file->first_path_is_class_root != first_path_is_class_root) {
            continue;
        }
        if (file->first_path != first_path) {
            continue;
        }
        return file;
    }
    return nullptr;
}

void ClassFileCache::add(ClassFile* file) {
    if (file == nullptr) {
        return;
    }
    files.push_back(IntrusivePointer<ClassFile>::retained(file));
}

bool ClassFileCache::find_with_dependencies(ClassSourcePath const* source, FilePath const* second, std::vector<ClassSourcePath> const* roots,
                                            std::vector<IntrusivePointer<ClassFile>>* found, std::string* error) const {
    std::vector<std::string> names;
    found->clear();
    if (error != nullptr) {
        error->clear();
    }
    auto* const first = find(source, second);
    if (first == nullptr) {
        if (error != nullptr) {
            format_text(*error, "%s", second->text.c_str());
        }
        found->clear();
        return false;
    }
    found->push_back(IntrusivePointer<ClassFile>::retained(first));
    for (std::size_t index = 0; index < found->size(); ++index) {
        auto* const requiring = (*found)[index].get();
        names.assign(requiring->referenced_class_names.begin(), requiring->referenced_class_names.end());
        for (auto const& name : names) {
            ClassFile* match = nullptr;
            for (auto const& root : *roots) {
                match = find_class_file(files, name, root);
                if (match != nullptr) {
                    break;
                }
            }
            if (match == nullptr) {
                if (error != nullptr) {
                    std::string required = name;
                    std::string requiring_name = requiring->name;
                    slashes_to_dots(required);
                    slashes_to_dots(requiring_name);
                    format_text(*error, "%s (Required by: %s)", required.c_str(), requiring_name.c_str());
                }
                found->clear();
                return false;
            }
            if (!contains(*found, match)) {
                found->push_back(IntrusivePointer<ClassFile>::retained(match));
            }
        }
    }
    return true;
}

void ClassFileCache::store_generated_class(ClassDeclaration* declaration) {
    auto taken = declaration->take_class_file();
    if (taken.get() == nullptr) {
        return;
    }
    declaration->compiling = false;
    auto* const cache_lock = lock.get();
    if (cache_lock != nullptr) {
        cache_lock->lock_for_writing();
    }
    auto* const file = taken.get();
    if (find_by_paths(file->first_path, file->first_path_is_class_root, file->second_path) == nullptr) {
        add(file);
    }
    if (cache_lock != nullptr) {
        cache_lock->unlock_after_writing();
    }
}

}
