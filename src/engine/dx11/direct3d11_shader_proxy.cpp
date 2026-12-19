#include "engine/dx11/direct3d11_shader_proxy.hpp"

#include "engine/dx11/direct3d11_renderer.hpp"
#include "engine/system.hpp"

#include <memory>
#include <utility>

namespace engine::dx11 {

template <typename ShaderInterface>
Direct3D11ShaderProxy<ShaderInterface>::Direct3D11ShaderProxy(std::string const& source, std::uint32_t flags, HighLevelShaderLanguage target,
                                                             char const* entry) {
    request = std::make_unique<Direct3D11ShaderCompileRequest>(
        Direct3D11ShaderCompileRequest{.source = source, .entry = entry, .flags = flags, .target = target});
}

template <typename ShaderInterface>
Direct3D11ShaderProxy<ShaderInterface>::~Direct3D11ShaderProxy() {
    join();
}

template <typename ShaderInterface>
void Direct3D11ShaderProxy<ShaderInterface>::submit() {
    if (shader != nullptr || job != nullptr || request == nullptr) {
        return;
    }
    IntrusivePointer<Direct3D11ShaderCompileRunnable<ShaderInterface>> runnable{new Direct3D11ShaderCompileRunnable<ShaderInterface>(std::move(request))};
    if (!Direct3D11Renderer::instance()->concurrent_creates || System::processor_information(ProcessorInformation::logical_processor_count) < 2) {
        runnable->run();
        shader = std::move(runnable->shader);
        reflection = std::move(runnable->reflection);
        return;
    }
    job = std::move(runnable);
    job->enqueue(BackgroundJobPriority::normal);
}

template <typename ShaderInterface>
void Direct3D11ShaderProxy<ShaderInterface>::join() {
    if (job == nullptr) {
        return;
    }
    job->wait_until_finished();
    shader = std::move(job->shader);
    reflection = std::move(job->reflection);
    job.reset();
}

template <typename ShaderInterface>
ShaderInterface* Direct3D11ShaderProxy<ShaderInterface>::acquire() {
    if (shader == nullptr) {
        join();
    }
    return shader.Get();
}

template <typename ShaderInterface>
ID3D11ShaderReflection* Direct3D11ShaderProxy<ShaderInterface>::acquire_reflection() {
    if (reflection == nullptr) {
        join();
    }
    return reflection.Get();
}

template struct Direct3D11ShaderProxy<ID3D11VertexShader>;
template struct Direct3D11ShaderProxy<ID3D11PixelShader>;

}
