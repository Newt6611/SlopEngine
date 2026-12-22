#include "engine/camera/camera.h"
#include "engine/rhi/sdl_command_buffer.h"
#include "engine/rhi/sdl_device.h"
#include "engine/rhi/sdl_graphics_pipeline.h"
#include "engine/rhi/sdl_index_buffer.h"
#include "engine/rhi/sdl_shader.h"
#include "engine/rhi/sdl_swapchain.h"
#include "engine/rhi/sdl_texture.h"
#include "engine/rhi/sdl_transfer_buffer.h"
#include "engine/rhi/sdl_vertex_buffer.h"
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

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <iterator>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <thread>

namespace {

struct Vertex {
    glm::vec2 position;
    glm::vec3 color;
};
static_assert(sizeof(Vertex) == 20 && offsetof(Vertex, color) == 8);

struct alignas(16) TransformUniform {
    glm::mat4 transform;
};
static_assert(sizeof(TransformUniform) == 64);

constexpr Vertex vertices[] = {
    {{-0.5f, 0.5f}, {1.0f, 0.0f, 0.0f}},
    {{0.5f, 0.5f}, {1.0f, 1.0f, 0.0f}},
    {{0.5f, -0.5f}, {0.0f, 1.0f, 1.0f}},
    {{-0.5f, -0.5f}, {0.0f, 0.0f, 1.0f}},
};

constexpr std::uint16_t indices[] = {
    0, 1, 2, 0, 2, 3,
};
static_assert(std::ranges::max(indices) < std::size(vertices));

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

std::optional<slop::SDLGraphicsPipeline>
create_triangle_pipeline(slop::SDLDevice& device, const slop::SDLSwapchain& swapchain) {
    constexpr auto format = slop::ShaderFormat::MSL;
    if (!slop::SDLShader::supports_format(device, format)) {
        std::puts("MSL unavailable. Running the clear pass only.");
        return std::nullopt;
    }

    const char* base_path = SDL_GetBasePath();
    if (!base_path) {
        throw std::runtime_error(std::string("Cannot locate sandbox: ") + SDL_GetError());
    }

    const std::string path = std::string(base_path) + "shaders/triangle.metal";
    size_t size = 0;
    std::unique_ptr<void, decltype(&SDL_free)> file(SDL_LoadFile(path.c_str(), &size), SDL_free);
    if (!file) {
        throw std::runtime_error("Cannot load " + path + ": " + SDL_GetError());
    }

    const std::span code(static_cast<const std::uint8_t*>(file.get()), size);
    slop::SDLShader vertex_shader(device, slop::ShaderStage::VERTEX, format, code, "vertex_main",
                                  1);
    slop::SDLShader fragment_shader(device, slop::ShaderStage::FRAGMENT, format, code,
                                    "fragment_main");
    constexpr slop::VertexAttribute attributes[] = {
        {0, slop::VertexFormat::FLOAT2, offsetof(Vertex, position)},
        {1, slop::VertexFormat::FLOAT3, offsetof(Vertex, color)},
    };
    const slop::VertexLayout layout{sizeof(Vertex), attributes};
    return std::optional<slop::SDLGraphicsPipeline>(std::in_place, device, swapchain, vertex_shader,
                                                    fragment_shader, layout, depth_format);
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
        slop::SDLDevice device;
        std::printf("GPU backend: %s\n", device.get_driver_name());
        slop::SDLSwapchain swapchain(device, window);
        std::optional<slop::SDLTexture> depth_texture;
        const auto pipeline = create_triangle_pipeline(device, swapchain);

        std::optional<slop::SDLVertexBuffer> vertex_buffer;
        std::optional<slop::SDLIndexBuffer> index_buffer;
        if (pipeline) {
            vertex_buffer.emplace(device, sizeof(vertices));
            index_buffer.emplace(device, sizeof(indices));
            slop::SDLTransferBuffer vertex_data(device, std::as_bytes(std::span{vertices}));
            slop::SDLTransferBuffer index_data(device, std::as_bytes(std::span{indices}));
            slop::SDLCommandBuffer upload(device);
            upload.upload_to_buffer(vertex_data, *vertex_buffer);
            upload.upload_to_buffer(index_data, *index_buffer);
            upload.submit();
        }

        constexpr slop::color clear_color{0.2f, 0.3f, 0.4f, 1.0f};
        const glm::mat4 identity{1.0f};
        const auto spin_position = glm::translate(identity, glm::vec3{-0.32f, 0.0f, -0.6f});
        const auto spin_scale = glm::scale(identity, glm::vec3{0.76f, 0.76f, 1.0f});
        const auto orbit_offset = glm::translate(identity, glm::vec3{0.54f, 0.0f, 0.0f});
        const auto orbit_scale = glm::scale(identity, glm::vec3{0.36f, 0.36f, 1.0f});

        constexpr float angular_speed = std::numbers::pi_v<float> / 2.0f;
        float angle = 0.0f;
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

            slop::SDLCommandBuffer command_buffer(device);
            const auto size = command_buffer.acquire_swapchain_texture(swapchain);
            if (size.width && size.height) {
                if (!depth_texture || depth_texture->get_width() != size.width ||
                    depth_texture->get_height() != size.height) {
                    depth_texture.emplace(device,
                                          slop::TextureDesc{
                                              .width = size.width,
                                              .height = size.height,
                                              .format = depth_format,
                                              .usage = slop::TextureUsage::DEPTH_STENCIL_TARGET,
                                          });
                }

                auto pass = command_buffer.begin_render_pass(*depth_texture, clear_color);
                if (pipeline) {
                    pass.bind_graphics_pipeline(*pipeline);
                    pass.bind_vertex_buffer(*vertex_buffer);
                    pass.bind_index_buffer(*index_buffer);

                    camera.set_aspect_ratio(pass.get_aspect_ratio());
                    const auto view_projection = camera.get_view_projection_matrix();
                    const auto rotation = glm::rotate(identity, angle, glm::vec3{0.0f, 0.0f, 1.0f});
                    const auto draw_square = [&](const glm::mat4& model) {
                        const TransformUniform transform{view_projection * model};
                        command_buffer.push_vertex_uniform_data(
                            0, std::as_bytes(std::span{&transform, 1}));
                        pass.draw_indexed(std::size(indices));
                    };

                    // Draw the nearer square first so overlap demonstrates the depth test.
                    draw_square(rotation * orbit_offset * orbit_scale);
                    draw_square(spin_position * rotation * spin_scale);
                }
            }
            command_buffer.submit();

            // Limit polling even when a minimized window has no texture.
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }

    return 0;
}
