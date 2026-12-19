#pragma once

#include <cstdint>

namespace engine {

enum class QueryType : std::uint8_t {
    samples_passed = 0,
    time_elapsed = 1,
};

struct OcclusionQuery {
    explicit OcclusionQuery(QueryType type);
    virtual ~OcclusionQuery();

    std::uint64_t result = 0;
    QueryType query_type = QueryType::samples_passed;

    virtual void begin() = 0;
    virtual void end() = 0;
    virtual bool fetch_result() = 0;
};

}
