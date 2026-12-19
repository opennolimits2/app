#include "engine/triangle_strip.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

namespace engine {
void TriangleStripList::merge_strips() {
    if (strips.empty()) {
        return;
    }
    auto const count = strips.size();
    auto const remove_strip = [&](std::size_t index) {
        ASSERT_VECTOR_INDEX(index, strips.size());

        auto const removed = std::move(strips[index]);
    };
    for (std::size_t outer = 0; outer != count; ++outer) {
        for (std::size_t inner = 0; inner != count; ++inner) {
            if (outer == inner) {
                continue;
            }
            ASSERT_VECTOR_INDEX(outer, strips.size());

            ASSERT_VECTOR_INDEX(inner, strips.size());

            auto* const target = strips[outer].get();
            auto* const source = strips[inner].get();
            if (target == nullptr || source == nullptr) {
                continue;
            }
            if (target->material != source->material) {
                continue;
            }
            auto& target_indices = target->indices;
            auto const& source_indices = source->indices;
            auto const target_count = target_indices.size();
            auto const source_count = source_indices.size();
            auto const* const target_end = target_indices.data() + target_count;
            auto const* const source_first = source_indices.data();
            auto const target_previous = target_end[-2];
            auto const target_last = target_end[-1];
            auto const source_a = source_first[0];
            auto const source_b = source_first[1];
            if ((target_count & 1) != 0) {
                if (source_count != 3) {
                    continue;
                }
                auto const source_c = source_first[2];
                if (source_a == target_last && source_b == target_previous) {
                    target_indices.push_back(source_c);
                } else if (source_b == target_last && source_c == target_previous) {
                    target_indices.push_back(source_a);
                } else if (source_c == target_last && source_a == target_previous) {
                    target_indices.push_back(source_b);
                } else {
                    continue;
                }
                remove_strip(inner);
                continue;
            }
            if (source_a == target_previous && source_b == target_last) {
                if (source_count >= 3) {
                    auto const bound = source_count > 3 ? source_count : 3;
                    for (std::size_t index = 2; index != bound; ++index) {
                        target_indices.push_back(source_indices.data()[index]);
                    }
                }
                remove_strip(inner);
                continue;
            }
            if (source_count != 3) {
                continue;
            }
            auto const source_c = source_first[2];
            if (source_b == target_previous && source_c == target_last) {
                target_indices.push_back(source_a);
            } else if (source_c == target_previous && source_a == target_last) {
                target_indices.push_back(source_b);
            } else {
                continue;
            }
            remove_strip(inner);
        }
    }
    for (auto position = static_cast<std::int64_t>(strips.size()) - 1; position != -1; --position) {
        ASSERT_VECTOR_INDEX(static_cast<std::size_t>(position), strips.size());

        if (strips[static_cast<std::size_t>(position)] == nullptr) {
            strips.erase(strips.begin() + position);
        }
    }
}
}
