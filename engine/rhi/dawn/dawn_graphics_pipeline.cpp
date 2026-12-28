#include "engine/rhi/dawn/dawn_graphics_pipeline.h"

#include "engine/core/logger.h"
#include "engine/rhi/dawn/dawn_device.h"
#include "engine/rhi/dawn/dawn_swapchain.h"
#include "engine/rhi/dawn/dawn_texture.h"

#include <string>
#include <string_view>
#include <vector>

namespace slop {
namespace {

class DawnShader final : public Shader {
public:
    DawnShader(const wgpu::Device& device, ShaderStage stage, const char* entry,
               wgpu::ShaderModule module, ShaderResources resources)
        : Device(device), Stage(stage), Entry(entry), Module(std::move(module)),
          Resources(resources) {}

    ShaderStage GetStage() const override { return Stage; }

    const wgpu::Device& Device;
    ShaderStage Stage;
    std::string Entry;
    wgpu::ShaderModule Module;
    ShaderResources Resources;
};

// WebGPU can return a non-null error object. Check validation before caching it.
void CheckValidation(const wgpu::Instance& instance, const wgpu::Device& device,
                     std::string_view label) {
    bool success = false;
    auto result = device.PopErrorScope(
        wgpu::CallbackMode::WaitAnyOnly,
        [&](wgpu::PopErrorScopeStatus status, wgpu::ErrorType type, wgpu::StringView message) {
            if (status == wgpu::PopErrorScopeStatus::Success && type == wgpu::ErrorType::NoError)
                success = true;
            else
                log::Error("Dawn validation: {}", std::string_view(message));
        });
    if (instance.WaitAny(result, UINT64_MAX) != wgpu::WaitStatus::Success || !success)
        log::Fatal("Dawn validation failed for {}", label);
}

} // namespace

std::unique_ptr<Shader> DawnDevice::CreateShader(ShaderStage stage, ShaderFormat format,
                                                 std::span<const std::uint8_t> code,
                                                 const char* entry, ShaderResources resources) {
    if (!SupportsShaderFormat(format) || code.empty() || !entry || !*entry)
        log::Fatal("Dawn requires WGSL source and an entry point");
    if (resources.Samplers && stage != ShaderStage::FRAGMENT)
        log::Fatal("Dawn currently supports only fragment sampler bindings");

    wgpu::ShaderSourceWGSL source{};
    source.code = wgpu::StringView(reinterpret_cast<const char*>(code.data()), code.size());
    wgpu::ShaderModuleDescriptor desc{};
    desc.label = entry;
    desc.nextInChain = &source;
    device_.PushErrorScope(wgpu::ErrorFilter::Validation);
    auto module = device_.CreateShaderModule(&desc);
    CheckValidation(instance_, device_, entry);
    if (!module)
        log::Fatal("Failed to create Dawn shader {}", entry);
    return std::make_unique<DawnShader>(device_, stage, entry, std::move(module), resources);
}

std::unique_ptr<GraphicsPipeline> DawnDevice::CreateGraphicsPipeline(const Swapchain* swapchain,
                                                                     const Shader& vertex,
                                                                     const Shader& fragment,
                                                                     VertexLayout layout,
                                                                     GraphicsPipelineState state) {
    const auto* surface = dynamic_cast<const DawnSwapchain*>(swapchain);
    const auto* vs = dynamic_cast<const DawnShader*>(&vertex);
    const auto* fs = dynamic_cast<const DawnShader*>(&fragment);
    if (state.ColorFormat.has_value() == (swapchain != nullptr))
        log::Fatal("Expected either an offscreen color format or a swapchain");
    if (swapchain && (!surface || surface->GetDevice().Get() != device_.Get()))
        log::Fatal("Expected a swapchain belonging to this Dawn device");
    if (!vs || !fs || vs->Device.Get() != device_.Get() || fs->Device.Get() != device_.Get())
        log::Fatal("Expected shaders belonging to this Dawn device");
    if (vs->Stage != ShaderStage::VERTEX || fs->Stage != ShaderStage::FRAGMENT)
        log::Fatal("Expected a vertex shader followed by a fragment shader");
    if (state.Depth || state.FillMode != FillMode::FILL)
        log::Fatal("Dawn currently supports filled color draws without depth");
    if ((layout.Stride == 0) != layout.Attributes.empty() || layout.Stride % 4)
        log::Fatal("Expected vertex attributes and a four-byte aligned stride, or an empty layout");

    std::vector<wgpu::VertexAttribute> attributes;
    attributes.reserve(layout.Attributes.size());
    for (const auto& input : layout.Attributes) {
        auto& attribute = attributes.emplace_back();
        attribute.shaderLocation = input.Location;
        attribute.offset = input.Offset;
        std::uint32_t width;
        switch (input.Format) {
        case VertexFormat::FLOAT2:
            attribute.format = wgpu::VertexFormat::Float32x2;
            width = 8;
            break;
        case VertexFormat::FLOAT3:
            attribute.format = wgpu::VertexFormat::Float32x3;
            width = 12;
            break;
        case VertexFormat::FLOAT4:
            attribute.format = wgpu::VertexFormat::Float32x4;
            width = 16;
            break;
        default:
            log::Fatal("Unknown vertex format");
        }
        if (input.Offset > layout.Stride || width > layout.Stride - input.Offset)
            log::Fatal("Vertex attribute exceeds the stride");
    }

    wgpu::ColorTargetState target{};
    target.format =
        state.ColorFormat ? ToDawnColorFormat(*state.ColorFormat) : surface->GetFormat();
    wgpu::BlendState blend{};
    if (state.BlendMode != BlendMode::OPAQUE) {
        const bool additive = state.BlendMode == BlendMode::ADDITIVE;
        blend.color.srcFactor = wgpu::BlendFactor::SrcAlpha;
        blend.color.dstFactor =
            additive ? wgpu::BlendFactor::One : wgpu::BlendFactor::OneMinusSrcAlpha;
        blend.alpha.srcFactor = additive ? wgpu::BlendFactor::Zero : wgpu::BlendFactor::One;
        blend.alpha.dstFactor = blend.color.dstFactor;
        target.blend = &blend;
    }
    wgpu::FragmentState fragment_state{};
    fragment_state.module = fs->Module;
    fragment_state.entryPoint = fs->Entry.c_str();
    fragment_state.targetCount = 1;
    fragment_state.targets = &target;
    wgpu::RenderPipelineDescriptor desc{};
    wgpu::VertexBufferLayout binding{};
    if (!attributes.empty()) {
        binding.arrayStride = layout.Stride;
        binding.stepMode = wgpu::VertexStepMode::Vertex;
        binding.attributeCount = attributes.size();
        binding.attributes = attributes.data();
        desc.vertex.bufferCount = 1;
        desc.vertex.buffers = &binding;
    }
    desc.vertex.module = vs->Module;
    desc.vertex.entryPoint = vs->Entry.c_str();
    desc.fragment = &fragment_state;
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.primitive.frontFace = wgpu::FrontFace::CCW;
    switch (state.CullMode) {
    case CullMode::NONE:
        desc.primitive.cullMode = wgpu::CullMode::None;
        break;
    case CullMode::FRONT:
        desc.primitive.cullMode = wgpu::CullMode::Front;
        break;
    case CullMode::BACK:
        desc.primitive.cullMode = wgpu::CullMode::Back;
        break;
    }

    device_.PushErrorScope(wgpu::ErrorFilter::Validation);
    auto pipeline = device_.CreateRenderPipeline(&desc);
    CheckValidation(instance_, device_, "graphics pipeline");
    if (!pipeline)
        log::Fatal("Failed to create Dawn graphics pipeline");
    return std::make_unique<DawnGraphicsPipeline>(device_, target.format, layout.Stride,
                                                  std::move(pipeline), vs->Resources.UniformBuffers,
                                                  fs->Resources);
}

} // namespace slop
