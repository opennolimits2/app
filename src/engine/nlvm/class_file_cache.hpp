#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/class_source_path.hpp"
#include "engine/read_write_lock.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::nlvm {
struct ClassDeclaration;
struct ClassFile;

struct ClassFileCache : RefObject {
    explicit ClassFileCache(bool create_lock);
    ~ClassFileCache() override;

    std::unique_ptr<ReadWriteLock> lock;
    std::vector<IntrusivePointer<ClassFile>> files;

    ClassFile* find(ClassSourcePath const* source, FilePath const* second) const;
    ClassFile* find_by_paths(std::string const& first_path, bool first_path_is_class_root, std::string const& second_path) const;
    void add(ClassFile* file);
    void store_generated_class(ClassDeclaration* declaration);
    bool find_with_dependencies(ClassSourcePath const* source, FilePath const* second, std::vector<ClassSourcePath> const* roots,
                                std::vector<IntrusivePointer<ClassFile>>* found, std::string* error) const;
};
}
