add_library(engine STATIC
    core/logger.h
    core/logger.cpp
    renderer/material.h
    renderer/material.cpp
    renderer/model.h
    renderer/model.cpp
    renderer/gltf.h
    renderer/gltf.cpp
    renderer/upload_batch.h
    renderer/upload_batch.cpp
    renderer/mesh.h
    renderer/mesh.cpp
    renderer/image.h
    renderer/image.cpp
    camera/camera.h
    camera/camera.cpp
    window/window.h
    window/sdl_window.h
    window/sdl_window.cpp
    rhi/device.h
    rhi/device.cpp
    rhi/sdl_resource.h
    rhi/transfer_buffer.h
    rhi/sdl_device.h
    rhi/sdl_device.cpp
    rhi/swapchain.h
    rhi/sdl_swapchain.h
    rhi/sdl_swapchain.cpp
    rhi/sampler.h
    rhi/sdl_sampler.h
    rhi/sdl_sampler.cpp
    rhi/texture.h
    rhi/sdl_texture.h
    rhi/sdl_texture.cpp
    rhi/sdl_texture_format.h
    rhi/copy_pass.h
    rhi/sdl_copy_pass.h
    rhi/sdl_copy_pass.cpp
    rhi/command_buffer.h
    rhi/sdl_command_buffer.h
    rhi/sdl_command_buffer.cpp
    rhi/shader.h
    rhi/sdl_shader.h
    rhi/sdl_shader.cpp
    rhi/graphics_pipeline.h
    rhi/sdl_graphics_pipeline.h
    rhi/sdl_graphics_pipeline.cpp
    rhi/render_pass.h
    rhi/sdl_render_pass.h
    rhi/sdl_render_pass.cpp
    rhi/vertex_buffer.h
    rhi/sdl_vertex_buffer.h
    rhi/sdl_vertex_buffer.cpp
    rhi/index_buffer.h
    rhi/sdl_index_buffer.h
    rhi/sdl_index_buffer.cpp
    rhi/sdl_transfer_buffer.h
    rhi/sdl_transfer_buffer.cpp
)

target_compile_features(engine PUBLIC cxx_std_23)
target_include_directories(engine PUBLIC "${PROJECT_SOURCE_DIR}")
target_link_libraries(engine PUBLIC glm::glm PRIVATE SDL3::SDL3-static stb_image cgltf spdlog::spdlog)
target_compile_definitions(engine PUBLIC GLM_FORCE_DEPTH_ZERO_TO_ONE)
