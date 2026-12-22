#include "engine/camera/camera.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_main.h>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <iterator>
#include <memory>
#include <numbers>
#include <span>
#include <stdexcept>
#include <string>
#include <thread>

namespace {

struct Corner {
    glm::vec3 position;
    glm::vec3 color;
};

struct Vertex {
    glm::vec3 position;
    glm::vec3 color;
    glm::vec2 uv;
};
static_assert(sizeof(Vertex) == 32 && offsetof(Vertex, uv) == 24);

struct alignas(16) TransformUniform {
    glm::mat4 transform;
};
static_assert(sizeof(TransformUniform) == 64);

// The first four corners lie on +Z. Each corner on -Z has the same index plus four.
constexpr Corner corners[] = {
    {{-0.5f, -0.5f, 0.5f}, {0.98f, 0.16f, 0.38f}},  {{0.5f, -0.5f, 0.5f}, {1.00f, 0.48f, 0.08f}},
    {{0.5f, 0.5f, 0.5f}, {1.00f, 0.92f, 0.35f}},    {{-0.5f, 0.5f, 0.5f}, {0.98f, 0.40f, 0.75f}},
    {{-0.5f, -0.5f, -0.5f}, {0.27f, 0.13f, 0.75f}}, {{0.5f, -0.5f, -0.5f}, {0.04f, 0.36f, 0.90f}},
    {{0.5f, 0.5f, -0.5f}, {0.05f, 0.92f, 0.80f}},   {{-0.5f, 0.5f, -0.5f}, {0.38f, 0.75f, 1.00f}},
};

// Each face needs its own UVs even where two faces share a corner.
constexpr Vertex face_vertex(std::size_t corner, float u, float v) {
    return {corners[corner].position, corners[corner].color, {u, v}};
}

// Bottom left, bottom right, top right, top left as seen from outside.
constexpr Vertex vertices[] = {
    face_vertex(0, 0, 1), face_vertex(1, 1, 1), face_vertex(2, 1, 0), face_vertex(3, 0, 0), // +Z
    face_vertex(5, 0, 1), face_vertex(4, 1, 1), face_vertex(7, 1, 0), face_vertex(6, 0, 0), // -Z
    face_vertex(1, 0, 1), face_vertex(5, 1, 1), face_vertex(6, 1, 0), face_vertex(2, 0, 0), // +X
    face_vertex(4, 0, 1), face_vertex(0, 1, 1), face_vertex(3, 1, 0), face_vertex(7, 0, 0), // -X
    face_vertex(3, 0, 1), face_vertex(2, 1, 1), face_vertex(6, 1, 0), face_vertex(7, 0, 0), // +Y
    face_vertex(4, 0, 1), face_vertex(5, 1, 1), face_vertex(1, 1, 0), face_vertex(0, 0, 0), // -Y
};

constexpr std::uint16_t indices[] = {
    0,  1,  2,  0,  2,  3,  4,  5,  6,  4,  6,  7,  8,  9,  10, 8,  10, 11,
    12, 13, 14, 12, 14, 15, 16, 17, 18, 16, 18, 19, 20, 21, 22, 20, 22, 23,
};
static_assert(std::ranges::max(indices) < std::size(vertices));

constexpr std::uint32_t checker_size = 8;

constexpr auto make_checkerboard() {
    using Texel = std::array<std::uint8_t, 4>;
    constexpr Texel light{255, 255, 255, 255};
    constexpr Texel dark{55, 55, 55, 255};
    std::array<Texel, checker_size * checker_size> pixels{};
    for (std::uint32_t y = 0; y < checker_size; ++y) {
        for (std::uint32_t x = 0; x < checker_size; ++x) {
            pixels[y * checker_size + x] = (x + y) % 2 == 0 ? light : dark;
        }
    }
    pixels[0] = {255, 0, 0, 255}; // Mark the UV origin.
    return pixels;
}

constexpr glm::vec3 initial_camera_position{0.0f, 0.0f, 2.0f};

void update_camera(slop::Camera& camera, float seconds, bool& projection_key_down) {
    constexpr float move_speed = 1.0f;
    constexpr float turn_speed = std::numbers::pi_v<float> / 2.0f;
    const bool* keys = SDL_GetKeyboardState(nullptr);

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

std::unique_ptr<slop::Shader> load_cube_shader(slop::Device& device, slop::ShaderStage stage,
                                               slop::ShaderFormat format, const char* extension) {
    const bool vertex = stage == slop::ShaderStage::VERTEX;
    const char* base_path = SDL_GetBasePath();
    if (!base_path) {
        throw std::runtime_error(std::string("Cannot locate sandbox: ") + SDL_GetError());
    }

    const std::string path =
        std::string(base_path) + "shaders/cube." + (vertex ? "vert." : "frag.") + extension;
    size_t size = 0;
    std::unique_ptr<void, decltype(&SDL_free)> file(SDL_LoadFile(path.c_str(), &size), SDL_free);
    if (!file) {
        throw std::runtime_error("Cannot load " + path + ": " + SDL_GetError());
    }

    const std::span code(static_cast<const std::uint8_t*>(file.get()), size);
    return device.create_shader(stage, format, code, vertex ? "vertex_main" : "fragment_main",
                                vertex ? slop::ShaderResources{.uniform_buffers = 1}
                                       : slop::ShaderResources{.samplers = 1});
}

std::unique_ptr<slop::GraphicsPipeline> create_cube_pipeline(slop::Device& device,
                                                             const slop::Swapchain& swapchain) {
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
        throw std::runtime_error("No supported shader format for the cube");
    }

    auto vertex_shader = load_cube_shader(device, slop::ShaderStage::VERTEX, format, extension);
    auto fragment_shader = load_cube_shader(device, slop::ShaderStage::FRAGMENT, format, extension);
    constexpr slop::VertexAttribute attributes[] = {
        {0, slop::VertexFormat::FLOAT3, offsetof(Vertex, position)},
        {1, slop::VertexFormat::FLOAT3, offsetof(Vertex, color)},
        {2, slop::VertexFormat::FLOAT2, offsetof(Vertex, uv)},
    };
    const slop::VertexLayout layout{sizeof(Vertex), attributes};
    constexpr slop::GraphicsPipelineState state{
        .cull_mode = slop::CullMode::BACK,
        .fill_mode = slop::FillMode::FILL,
        .depth =
            slop::DepthState{
                .format = depth_format,
                .compare_op = slop::CompareOp::LESS,
                .enable_test = true,
                .enable_write = true,
            },
    };
    return device.create_graphics_pipeline(swapchain, *vertex_shader, *fragment_shader, layout,
                                           state);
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
        std::printf("GPU backend: %s\n", device->get_driver_name());
        auto swapchain = device->create_swapchain(window);
        std::unique_ptr<slop::Texture> depth_texture;
        const auto pipeline = create_cube_pipeline(*device, *swapchain);

        auto checker = device->create_texture({
            .width = checker_size,
            .height = checker_size,
            .format = slop::TextureFormat::RGBA8_UNORM,
            .usage = slop::TextureUsage::SAMPLED,
        });
        auto sampler = device->create_sampler({
            .filter = slop::Filter::NEAREST,
            .address_mode = slop::AddressMode::CLAMP_TO_EDGE,
        });
        auto vertex_buffer = device->create_vertex_buffer(sizeof(vertices));
        auto index_buffer = device->create_index_buffer(sizeof(indices));
        {
            auto vertex_data = device->create_transfer_buffer(std::as_bytes(std::span{vertices}));
            auto index_data = device->create_transfer_buffer(std::as_bytes(std::span{indices}));
            constexpr auto pixels = make_checkerboard();
            auto texture_data = device->create_transfer_buffer(std::as_bytes(std::span{pixels}));
            auto upload = device->create_command_buffer();
            upload->upload_to_buffer(*vertex_data, *vertex_buffer);
            upload->upload_to_buffer(*index_data, *index_buffer);
            upload->upload_to_texture(*texture_data, *checker);
            upload->submit();
        }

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
            update_camera(camera, delta_time.count(), projection_key_down);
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
                pass->bind_graphics_pipeline(*pipeline);
                pass->bind_vertex_buffer(*vertex_buffer);
                pass->bind_index_buffer(*index_buffer);
                pass->bind_fragment_sampler(0, *checker, *sampler);

                camera.set_aspect_ratio(pass->get_aspect_ratio());
                const auto model = glm::rotate(tilt, angle, glm::vec3{0.0f, 1.0f, 0.0f});
                const TransformUniform transform{camera.get_view_projection_matrix() * model};
                command_buffer->push_vertex_uniform_data(0,
                                                         std::as_bytes(std::span{&transform, 1}));
                pass->draw_indexed(std::size(indices));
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
