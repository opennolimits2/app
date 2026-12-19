#pragma once

#include "engine/lightwave/envelope_lws3.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <map>
#include <memory>
#include <vector>

namespace engine {
struct Node;
}

namespace engine::lightwave {
struct Node_LWS3 {
    virtual ~Node_LWS3();

    std::vector<std::unique_ptr<Envelope_LWS3>> envelopes;
    Node_LWS3* parent = nullptr;
    Vector3<float> pivot;

    void add_envelope(std::unique_ptr<Envelope_LWS3> envelope);
    Envelope_LWS3 const* envelope_at(std::size_t index) const;
    void convert_motion(Node* node) const;
};
}
