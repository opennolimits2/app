#pragma once

#include "engine/dx11/direct3d11.hpp"
#include "engine/occlusion_query.hpp"

#include <cstdint>

namespace engine::dx11 {

struct Direct3D11OcclusionQuery : OcclusionQuery {
    enum class State : std::uint8_t {
        idle = 0,
        running = 1,
        ended = 2,
    };

    Microsoft::WRL::ComPtr<ID3D11Query> occlusion_query;
    Microsoft::WRL::ComPtr<ID3D11Query> disjoint_query;
    Microsoft::WRL::ComPtr<ID3D11Query> start_query;
    Microsoft::WRL::ComPtr<ID3D11Query> end_query;
    State state = State::idle;

    explicit Direct3D11OcclusionQuery(QueryType type);
    ~Direct3D11OcclusionQuery() override;
    void begin() override;
    void end() override;
    bool fetch_result() override;

    void create_queries(ID3D11Device* device);
    bool queries_valid() const;

private:
    static void create_query(ID3D11Device* device, D3D11_QUERY type, Microsoft::WRL::ComPtr<ID3D11Query>& query, char const* failure);
};

}
