#include "engine/camera/camera.h"
#include "engine/renderer/gltf.h"
#include "engine/renderer/image.h"
#include "engine/renderer/material.h"
#include "engine/renderer/model.h"
#include "engine/renderer/upload_batch.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_main.h>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <limits>
#include <memory>
#include <numbers>
#include <span>
#include <stdexcept>
#include <string>
#include <thread>

namespace {

struct alignas(16) TransformUniform {
    glm::mat4 transform;
    glm::mat4 normal_transform;
    std::uint32_t show_normals;
    std::uint32_t padding[3]{};
};
static_assert(sizeof(TransformUniform) == 144);

constexpr glm::vec3 initial_camera_position{0.0f, 0.0f, 2.0f};

// Fit all instances together so their relative sizes and positions are preserved.
glm::mat4 fit_preview(const slop::ModelData& data, const slop::Model& model) {
    glm::vec3 low(std::numeric_limits<float>::max());
    glm::vec3 high(std::numeric_limits<float>::lowest());
    for (const auto& instance : model.get_instances()) {
        for (const auto& vertex : data.meshes[instance.mesh_index].vertices) {
            const glm::vec3 position(instance.transform * glm::vec4(vertex.position, 1.0f));
            low = glm::min(low, position);
            high = glm::max(high, position);
        }
    }
    const auto center = (low + high) * 0.5f;
    const float diameter = glm::length(high - low);
    if (!(diameter > 0.0f) || !std::isfinite(diameter)) {
        throw std::runtime_error("Invalid model bounds");
    }
    const auto scale = glm::scale(glm::mat4(1.0f), glm::vec3(1.6f / diameter));
    return glm::translate(scale, -center);
}

void update_camera(slop::Camera& camera, const bool* keys, float seconds,
                   bool& projection_key_down) {
    constexpr float move_speed = 1.0f;
    constexpr float turn_speed = std::numbers::pi_v<float> / 2.0f;

    if (keys[SDL_SCANCODE_P] && !projection_key_down) {
        if (camera.get_projection_type() == slop::ProjectionType::PERSPECTIVE) {
            camera.set_orthographic(2.0f, 0.1f, 100.0f);
        } else {
            camera.set_perspective(glm::radians(60.0f), 0.1f, 100.0f);
        }
    }
    projection_key_down = keys[SDL_SCANCODE_P];

    if (keys[SDL_SCANCODE_R]) {
        camera.set_position(initial_camera_position);
        camera.set_rotation({1.0f, 0.0f, 0.0f, 0.0f});
        return;
    }

    const int turn = keys[SDL_SCANCODE_Q] - keys[SDL_SCANCODE_E];
    if (turn != 0) {
        const auto roll = glm::angleAxis(turn * turn_speed * seconds, glm::vec3{0.0f, 0.0f, 1.0f});
        camera.set_rotation(camera.get_rotation() * roll);
    }

    const glm::vec3 direction(keys[SDL_SCANCODE_D] - keys[SDL_SCANCODE_A],
                              keys[SDL_SCANCODE_W] - keys[SDL_SCANCODE_S],
                              keys[SDL_SCANCODE_X] - keys[SDL_SCANCODE_Z]);
    if (direction != glm::vec3{0.0f}) {
        const auto world_direction = camera.get_rotation() * glm::normalize(direction);
        camera.set_position(camera.get_position() + world_direction * move_speed * seconds);
    }
}

constexpr auto depth_format = slop::TextureFormat::DEPTH16_UNORM;

std::string asset_path(const std::string& relative_path) {
    const char* base_path = SDL_GetBasePath();
    if (!base_path) {
        throw std::runtime_error(std::string("Cannot locate sandbox: ") + SDL_GetError());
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
        throw std::runtime_error("Cannot load " + path + ": " + SDL_GetError());
    }

    const std::span code(static_cast<const std::uint8_t*>(file.get()), size);
    return device.create_shader(stage, format, code, vertex ? "vertex_main" : "fragment_main",
                                vertex
                                    ? slop::ShaderResources{.uniform_buffers = 1}
                                    : slop::ShaderResources{.uniform_buffers = 1, .samplers = 2});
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
        throw std::runtime_error("No supported shader format for the mesh");
    }

    auto vertex_shader = load_mesh_shader(device, slop::ShaderStage::VERTEX, format, extension);
    auto fragment_shader = load_mesh_shader(device, slop::ShaderStage::FRAGMENT, format, extension);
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

std::unique_ptr<slop::Texture> create_texture(slop::Device& device, const slop::Image& image) {
    return device.create_texture({
        .width = image.width,
        .height = image.height,
        .format = slop::TextureFormat::RGBA8_UNORM,
        .usage = slop::TextureUsage::SAMPLED,
    });
}

void draw_mesh(slop::CommandBuffer& commands, slop::RenderPass& pass, const slop::Model& model,
               std::size_t mesh_index) {
    const auto& mesh = model.get_mesh(mesh_index);
    mesh.bind(pass);
    for (const auto& primitive : mesh.get_primitives()) {
        const auto& color = model.get_material(primitive.material_index).base_color_factor;
        commands.push_fragment_uniform_data(0, std::as_bytes(std::span{&color, 1}));
        pass.draw_indexed(primitive.index_count, primitive.first_index);
    }
}

} // namespace

int main(int, char**) {
    try {
        auto data = slop::load_gltf_model(asset_path("models/assembly.glb"));

        slop::SDLWindow window({
            .title = "Slop Engine",
            .width = 1280,
            .height = 720,
            .resizable = true,
        });
        auto device = slop::create_device(slop::Backend::SDL);
        std::printf("GPU backend: %s\n", device->get_driver_name());
        auto swapchain = device->create_swapchain(window);
        std::unique_ptr<slop::Texture> depth_texture;
        slop::Model model(*device, data);
        const auto preview = fit_preview(data, model);
        const auto pipeline = create_mesh_pipeline(*device, *swapchain, slop::CullMode::BACK);
        // Reflections reverse triangle winding. Only create the second pipeline when needed.
        const bool has_mirror =
            std::ranges::any_of(model.get_instances(), &slop::MeshInstance::mirrored);
        const auto mirrored_pipeline =
            has_mirror ? create_mesh_pipeline(*device, *swapchain, slop::CullMode::FRONT) : nullptr;
        std::unique_ptr<slop::Texture> base_texture;
        std::unique_ptr<slop::Texture> detail_texture;
        {
            const auto base = slop::load_image(asset_path("textures/checker.png"));
            // Multiplying by white preserves the base texture.
            constexpr std::byte white{255};
            const slop::Image detail{1, 1, {white, white, white, white}};

            base_texture = create_texture(*device, base);
            detail_texture = create_texture(*device, detail);

            slop::UploadBatch batch;
            model.queue_upload(batch, data);
            batch.add(base.pixels, *base_texture);
            batch.add(detail.pixels, *detail_texture);

            auto commands = device->create_command_buffer();
            {
                auto pass = commands->begin_copy_pass();
                batch.record(*device, *pass);
            }
            commands->submit();
            data = {};
        }

        auto nearest_sampler = device->create_sampler({
            .filter = slop::Filter::NEAREST,
            .address_mode = slop::AddressMode::CLAMP_TO_EDGE,
        });

        auto linear_sampler = device->create_sampler({
            .filter = slop::Filter::LINEAR,
            .address_mode = slop::AddressMode::CLAMP_TO_EDGE,
        });
        const slop::Material nearest_material{
            .pipeline = *pipeline,
            .textures = {{*base_texture, *nearest_sampler}, {*detail_texture, *nearest_sampler}},
        };
        const slop::Material linear_material{
            .pipeline = *pipeline,
            .textures = {{*base_texture, *linear_sampler}, {*detail_texture, *linear_sampler}},
        };

        const auto& reverse = mirrored_pipeline ? *mirrored_pipeline : *pipeline;
        const slop::Material mirrored_nearest{reverse, nearest_material.textures};
        const slop::Material mirrored_linear{reverse, linear_material.textures};

        constexpr slop::ColorAttachment background{
            .load_op = slop::LoadOp::CLEAR,
            .store_op = slop::StoreOp::STORE,
            .clear_color = {0.2f, 0.3f, 0.4f, 1.0f},
        };
        const glm::mat4 identity{1.0f};
        const auto tilt = glm::rotate(identity, glm::radians(25.0f), glm::vec3{1.0f, 0.0f, 0.0f});
        constexpr float angular_speed = std::numbers::pi_v<float> / 4.0f;
        float angle = glm::radians(-35.0f);
        slop::Camera camera;
        camera.set_position(initial_camera_position);
        bool projection_key_down = false;
        auto previous_time = std::chrono::steady_clock::now();

        while (true) {
            window.poll_events();
            if (window.should_close()) {
                break;
            }

            const auto now = std::chrono::steady_clock::now();
            const std::chrono::duration<float> delta_time = now - previous_time;
            previous_time = now;
            const bool* keys = SDL_GetKeyboardState(nullptr);
            update_camera(camera, keys, delta_time.count(), projection_key_down);
            angle = std::fmod(angle + angular_speed * delta_time.count(),
                              2.0f * std::numbers::pi_v<float>);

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
                const auto& material = keys[SDL_SCANCODE_F] ? linear_material : nearest_material;
                const auto& mirrored = keys[SDL_SCANCODE_F] ? mirrored_linear : mirrored_nearest;

                camera.set_aspect_ratio(pass->get_aspect_ratio());
                const auto rotation = glm::rotate(tilt, angle, glm::vec3{0.0f, 1.0f, 0.0f});
                const auto view_projection = camera.get_view_projection_matrix();
                const slop::Material* bound = nullptr;
                for (const auto& instance : model.get_instances()) {
                    const auto& selected = instance.mirrored ? mirrored : material;
                    if (bound != &selected) {
                        selected.bind(*pass);
                        bound = &selected;
                    }
                    const auto world = rotation * preview * instance.transform;
                    const TransformUniform transform{
                        .transform = view_projection * world,
                        .normal_transform = glm::transpose(glm::inverse(world)),
                        .show_normals = keys[SDL_SCANCODE_N] ? 1u : 0u,
                    };
                    command_buffer->push_vertex_uniform_data(
                        0, std::as_bytes(std::span{&transform, 1}));
                    draw_mesh(*command_buffer, *pass, model, instance.mesh_index);
                }
            }
            command_buffer->submit();

            // Limit polling even when a minimized window has no texture.
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }

    return 0;
}
