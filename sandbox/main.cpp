#include "engine/camera/camera.h"
#include "engine/core/logger.h"
#include "engine/renderer/gltf.h"
#include "engine/renderer/model.h"
#include "engine/renderer/upload_batch.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"
#include "sandbox/shaders/mesh_limits.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_main.h>

#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <span>
#include <string>
#include <thread>

namespace {

constexpr auto depth_format = slop::TextureFormat::DEPTH16_UNORM;

std::string asset_path(const std::string& relative_path) {
    const char* base_path = SDL_GetBasePath();
    if (!base_path) {
        slop::log::fatal("Cannot locate sandbox: {}", SDL_GetError());
    }

    return base_path + relative_path;
}

std::unique_ptr<slop::Shader> load_mesh_shader(slop::Device& device, slop::ShaderStage stage,
                                               slop::ShaderFormat format, const char* extension) {
    const bool vertex = stage == slop::ShaderStage::VERTEX;
    const std::string path =
        asset_path(std::string("shaders/mesh.") + (vertex ? "vert." : "frag.") + extension);
    size_t size = 0;
    std::unique_ptr<void, decltype(&SDL_free)> file(SDL_LoadFile(path.c_str(), &size), SDL_free);
    if (!file) {
        slop::log::error("Cannot load {}: {}", path, SDL_GetError());
        return nullptr;
    }

    const std::span code(static_cast<const std::uint8_t*>(file.get()), size);
    return device.create_shader(stage, format, code, vertex ? "vertex_main" : "fragment_main",
                                slop::ShaderResources{.uniform_buffers = vertex ? 3u : 2u});
}

std::unique_ptr<slop::GraphicsPipeline> create_mesh_pipeline(slop::Device& device,
                                                             const slop::Swapchain& swapchain,
                                                             slop::CullMode cull_mode) {
    slop::ShaderFormat format;
    const char* extension;
    if (device.supports_shader_format(slop::ShaderFormat::MSL)) {
        format = slop::ShaderFormat::MSL;
        extension = "msl";
    } else if (device.supports_shader_format(slop::ShaderFormat::DXIL)) {
        format = slop::ShaderFormat::DXIL;
        extension = "dxil";
    } else if (device.supports_shader_format(slop::ShaderFormat::SPIRV)) {
        format = slop::ShaderFormat::SPIRV;
        extension = "spv";
    } else {
        slop::log::fatal("No supported shader format for the mesh");
    }

    auto vertex_shader = load_mesh_shader(device, slop::ShaderStage::VERTEX, format, extension);
    if (!vertex_shader) {
        return nullptr;
    }
    auto fragment_shader = load_mesh_shader(device, slop::ShaderStage::FRAGMENT, format, extension);
    if (!fragment_shader) {
        return nullptr;
    }
    const slop::GraphicsPipelineState state{
        .cull_mode = cull_mode,
        .fill_mode = slop::FillMode::FILL,
        .depth =
            slop::DepthState{
                .format = depth_format,
                .compare_op = slop::CompareOp::LESS,
                .enable_test = true,
                .enable_write = true,
            },
    };
    return device.create_graphics_pipeline(swapchain, *vertex_shader, *fragment_shader,
                                           slop::Vertex::get_layout(), state);
}

void upload_model(slop::Device& device, const slop::Model& model, const slop::ModelData& data) {
    slop::UploadBatch batch;
    model.queue_upload(batch, data);
    auto commands = device.create_command_buffer();
    {
        auto pass = commands->begin_copy_pass();
        batch.record(device, *pass);
    }
    commands->submit();
}

struct LightingUniform {
    glm::vec4 camera_position;
    glm::vec4 light_direction;
};

struct MaterialUniform {
    glm::vec4 base_color_factor;
    float shininess;
    float padding[3]{};
};

static_assert(sizeof(LightingUniform) == 32 && sizeof(MaterialUniform) == 32);

void push_frame_uniforms(slop::CommandBuffer& commands, const slop::Camera& camera) {
    const auto view_projection = camera.get_view_projection_matrix();
    const LightingUniform lighting{
        .camera_position = glm::vec4(camera.get_position(), 1.0f),
        .light_direction = glm::vec4(glm::normalize(glm::vec3{-0.4f, 0.8f, 0.5f}), 0.0f),
    };
    commands.push_vertex_uniform_data(0, std::as_bytes(std::span{&view_projection, 1}));
    commands.push_fragment_uniform_data(0, std::as_bytes(std::span{&lighting, 1}));
}

void draw_model(slop::CommandBuffer& commands, slop::RenderPass& pass, const slop::Model& model,
                const glm::mat4& world) {
    model.bind(pass);
    auto instances = model.get_instances();
    std::array<glm::mat4, max_instances_per_draw> model_matrices;
    // Use float4x4 for both arrays so C++ and HLSL agree on column padding.
    std::array<glm::mat4, max_instances_per_draw> normal_matrices;
    while (!instances.empty()) {
        const auto mesh_index = instances.front().mesh_index;
        std::uint32_t count = 0;
        while (count < instances.size() && count < model_matrices.size() &&
               instances[count].mesh_index == mesh_index) {
            const auto model_to_world = world * instances[count].transform;
            model_matrices[count] = model_to_world;
            normal_matrices[count] = glm::mat4(glm::inverseTranspose(glm::mat3(model_to_world)));
            ++count;
        }
        // Each draw starts at instance 0, including the next batch of a large mesh group.
        commands.push_vertex_uniform_data(1, std::as_bytes(std::span(model_matrices).first(count)));
        commands.push_vertex_uniform_data(2, std::as_bytes(std::span(normal_matrices).first(count)));

        const auto& mesh = model.get_mesh(mesh_index);
        for (const auto& primitive : mesh.primitives) {
            const auto& material = model.get_material(primitive.material_index);
            const MaterialUniform surface{
                .base_color_factor = material.base_color_factor,
                .shininess = 32.0f,
            };
            commands.push_fragment_uniform_data(1, std::as_bytes(std::span{&surface, 1}));
            pass.draw_indexed(primitive.index_count, mesh.index_offset + primitive.first_index,
                              mesh.vertex_offset, count);
        }
        instances = instances.subspan(count);
    }
}

} // namespace

int main(int, char**) {
    try {
        slop::SDLWindow window({
            .title = "Slop Engine",
            .width = 1280,
            .height = 720,
            .resizable = true,
        });
        auto device = slop::create_device(slop::Backend::SDL);
        slop::log::info("GPU backend: {}", device->get_driver_name());
        auto swapchain = device->create_swapchain(window);
        std::unique_ptr<slop::Texture> depth_texture;
        auto data = slop::load_gltf_model(asset_path("models/assembly.glb"));
        slop::Model model(*device, data);
        upload_model(*device, model, data);
        data = {};

        // Mirrored nodes reverse winding. Use a two-sided preview for mixed models.
        const bool mirrored =
            std::ranges::any_of(model.get_instances(), &slop::MeshInstance::mirrored);
        const auto pipeline = create_mesh_pipeline(
            *device, *swapchain, mirrored ? slop::CullMode::NONE : slop::CullMode::BACK);
        if (!pipeline) {
            return 1;
        }
        slop::Camera camera;
        camera.set_position({0.0f, 0.0f, 5.0f});
        const auto tilt = glm::rotate(glm::mat4(1.0f), glm::radians(25.0f), glm::vec3{1, 0, 0});
        const auto world = glm::rotate(tilt, glm::radians(-35.0f), glm::vec3{0, 1, 0});
        constexpr slop::ColorAttachment background{.clear_color = {0.2f, 0.3f, 0.4f, 1.0f}};

        while (true) {
            window.poll_events();
            if (window.should_close()) {
                break;
            }

            auto command_buffer = device->create_command_buffer();
            const auto size = command_buffer->acquire_swapchain_texture(*swapchain);
            if (size.width && size.height) {
                if (!depth_texture || depth_texture->get_width() != size.width ||
                    depth_texture->get_height() != size.height) {
                    depth_texture = device->create_texture(slop::TextureDesc{
                        .width = size.width,
                        .height = size.height,
                        .format = depth_format,
                        .usage = slop::TextureUsage::DEPTH_STENCIL_TARGET,
                    });
                }

                auto pass = command_buffer->begin_render_pass(
                    background, slop::DepthAttachment{.texture = *depth_texture});
                pass->bind_graphics_pipeline(*pipeline);
                camera.set_aspect_ratio(pass->get_aspect_ratio());
                push_frame_uniforms(*command_buffer, camera);
                draw_model(*command_buffer, *pass, model, world);
            }
            command_buffer->submit();

            // Limit polling even when a minimized window has no texture.
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
    } catch (const slop::log::FatalError&) {
        return 1;
    } catch (const std::exception& error) {
        slop::log::error("{}", error.what());
        return 1;
    }

    return 0;
}
