#include "engine/dx11/direct3d11_occlusion_query.hpp"

#include "engine/dx11/direct3d11_renderer.hpp"
#include "engine/dx11/direct3d11_result.hpp"
#include "engine/log_function.hpp"

#include <mutex>

namespace engine::dx11 {

Direct3D11OcclusionQuery::Direct3D11OcclusionQuery(QueryType type) : OcclusionQuery(type) {
}

Direct3D11OcclusionQuery::~Direct3D11OcclusionQuery() = default;

void Direct3D11OcclusionQuery::create_query(ID3D11Device* device, D3D11_QUERY type, Microsoft::WRL::ComPtr<ID3D11Query>& query, char const* failure) {
    D3D11_QUERY_DESC const description = {.Query = type, .MiscFlags = 0};
    HRESULT result = S_OK;
    {
        std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
        result = device->CreateQuery(&description, query.GetAddressOf());
    }
    if (result < 0) {
        log_error(failure, Direct3D11Result::text(device, result).c_str());
        Direct3D11Result::handle_device_error(device, result);
    }
}

void Direct3D11OcclusionQuery::create_queries(ID3D11Device* device) {
    occlusion_query.Reset();
    disjoint_query.Reset();
    start_query.Reset();
    end_query.Reset();
    if (query_type == QueryType::samples_passed) {
        create_query(device, D3D11_QUERY_OCCLUSION, occlusion_query, "Failed to create occlusion query: %s\n");
    } else if (query_type == QueryType::time_elapsed) {
        create_query(device, D3D11_QUERY_TIMESTAMP_DISJOINT, disjoint_query, "Failed to create timestamp disjoint query: %s\n");
        create_query(device, D3D11_QUERY_TIMESTAMP, start_query, "Failed to create timestamp query: %s\n");
        create_query(device, D3D11_QUERY_TIMESTAMP, end_query, "Failed to create timestamp query: %s\n");
    }
    state = State::idle;
}

bool Direct3D11OcclusionQuery::queries_valid() const {
    if (query_type == QueryType::samples_passed) {
        return occlusion_query != nullptr;
    }
    return disjoint_query != nullptr && start_query != nullptr && end_query != nullptr;
}

void Direct3D11OcclusionQuery::begin() {
    auto* const device_context = Direct3D11Renderer::instance()->device_context.Get();
    if (device_context == nullptr || state != State::idle) {
        return;
    }
    state = State::running;
    result = 0;
    if (query_type == QueryType::samples_passed) {
        device_context->Begin(occlusion_query.Get());
        return;
    }
    if (query_type == QueryType::time_elapsed) {
        device_context->Begin(disjoint_query.Get());
        device_context->End(start_query.Get());
    }
}

void Direct3D11OcclusionQuery::end() {
    auto* const device_context = Direct3D11Renderer::instance()->device_context.Get();
    if (device_context == nullptr || state != State::running) {
        return;
    }
    state = State::ended;
    result = 0;
    if (query_type == QueryType::samples_passed) {
        device_context->End(occlusion_query.Get());
        return;
    }
    device_context->End(end_query.Get());
    device_context->End(disjoint_query.Get());
}

bool Direct3D11OcclusionQuery::fetch_result() {
    auto* const device_context = Direct3D11Renderer::instance()->device_context.Get();
    if (device_context == nullptr) {
        result = 0;
        return true;
    }
    if (state == State::idle) {
        return true;
    }
    if (state != State::ended) {
        return false;
    }
    UINT const flags = D3D11_ASYNC_GETDATA_DONOTFLUSH;
    HRESULT status = S_OK;
    if (query_type == QueryType::samples_passed) {
        UINT64 samples = 0;
        status = device_context->GetData(occlusion_query.Get(), &samples, sizeof(samples), flags);
        if (status == S_OK) {
            result = samples;
            state = State::idle;
            return true;
        }
    } else {
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT disjoint = {};
        status = device_context->GetData(disjoint_query.Get(), &disjoint, sizeof(disjoint), flags);
        if (status == S_OK) {
            if (disjoint.Disjoint != FALSE) {
                result = 0;
                state = State::idle;
                return true;
            }
            UINT64 start = 0;
            status = device_context->GetData(start_query.Get(), &start, sizeof(start), flags);
            if (status == S_OK) {
                UINT64 finish = 0;
                status = device_context->GetData(end_query.Get(), &finish, sizeof(finish), flags);
                if (status == S_OK) {
                    auto const elapsed = static_cast<double>(finish - start) / static_cast<double>(disjoint.Frequency) * 1000000000.0;
                    result = static_cast<std::uint64_t>(elapsed);
                    state = State::idle;
                    return true;
                }
            }
        }
    }
    if (status != S_FALSE) {
        result = 0;
        state = State::idle;
        return true;
    }
    return false;
}

}
