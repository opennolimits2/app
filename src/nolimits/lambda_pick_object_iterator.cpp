#include "nolimits/lambda_pick_object_iterator.hpp"

#include "nolimits/park.hpp"
#include "nolimits/pick_object_iterator.hpp"

#include <cstdint>

namespace nolimits {

void LambdaPickObjectIterator::visit(void* object, std::int64_t index, std::uint64_t sub_index) {
    if (!(*callback)(object, index, sub_index)) {
        finished = true;
    }
}

}
