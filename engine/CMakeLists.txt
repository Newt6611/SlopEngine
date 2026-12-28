add_library(engine STATIC
    app/app.h
    app/app.cpp
    audio/audio_bus.h
    audio/audio_system.h
    audio/audio_system.cpp
    assets/easing.h
    assets/animation_clip.h
    assets/animation_clip.cpp
    assets/animation_library.h
    assets/animation_library.cpp
    assets/sprite_animation_clip.h
    assets/sprite_animation_clip.cpp
    assets/sprite_animation_library.h
    assets/sprite_animation_library.cpp
    assets/asset_manager.h
    assets/asset_manager.cpp
    assets/shader_compiler.h
    assets/shader_compiler.cpp
    assets/font.h
    assets/font.cpp
    assets/sprite.h
    assets/sprite.cpp
    assets/sprite_sheet.h
    assets/sprite_sheet.cpp
    core/logger.h
    core/logger.cpp
    core/timer.h
    ecs/hierarchy.h
    ecs/hierarchy.cpp
    ecs/phases.h
    modules/modules.h
    modules/modules.cpp
    ecs/pipeline.h
    ecs/pipeline.cpp
    components/audio_source.h
    components/button.h
    components/control.h
    components/draggable.h
    components/label.h
    components/localized_text.h
    localization/localization.h
    localization/localization.cpp
    components/stack_layout.h
    components/ui_image.h
    components/animation_player.h
    components/animation_player.cpp
    components/sprite_animator.h
    components/sprite_animator.cpp
    components/transform.h
    components/transform.cpp
    components/light.h
    components/mesh_renderer.h
    components/sprite_renderer.h
    systems/animation_system.h
    systems/animation_system.cpp
    systems/sprite_animation_system.h
    systems/sprite_animation_system.cpp
    systems/transform_system.h
    systems/transform_system.cpp
    systems/ui_input_system.h
    systems/ui_input_system.cpp
    systems/ui_traversal.h
    systems/localization_system.h
    systems/localization_system.cpp
    systems/ui_layout_system.h
    systems/ui_layout_system.cpp
    systems/ui_render_system.h
    systems/ui_render_system.cpp
    systems/render_system.h
    systems/render_system.cpp
    input/input.h
    input/sdl_input.h
    input/sdl_input.cpp
    renderer/render_scene.h
    renderer/render_pipeline.h
    renderer/render_pipeline_2d.h
    renderer/render_pipeline_2d.cpp
    renderer/text_align.h
    renderer/canvas_2d.h
    renderer/canvas_2d.cpp
    renderer/particle_system_2d.h
    renderer/particle_system_2d.cpp
    renderer/canvas_renderer.h
    renderer/canvas_renderer.cpp
    renderer/post_process_2d.h
    renderer/post_process_2d.cpp
    renderer/sprite_pass.h
    renderer/sprite_pass.cpp
    renderer/sprite_batch.h
    renderer/sprite_batch.cpp
    renderer/forward_render_pipeline.h
    renderer/forward_render_pipeline.cpp
    renderer/renderer.h
    renderer/renderer.cpp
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
    components/fly_camera_controller.h
    systems/fly_camera_system.h
    systems/fly_camera_system.cpp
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
target_link_libraries(engine PUBLIC glm::glm flecs::flecs_static PRIVATE miniaudio miniaudio_common_options nlohmann_json::nlohmann_json slang SDL3::SDL3-static stb_headers cgltf mikktspace spdlog::spdlog)
target_compile_definitions(engine PUBLIC GLM_FORCE_DEPTH_ZERO_TO_ONE)

if(CMAKE_CONFIGURATION_TYPES OR CMAKE_BUILD_TYPE MATCHES "^[Dd][Ee][Bb][Uu][Gg]$")
    set(imgui_dir "${PROJECT_SOURCE_DIR}/submodule/imgui")
    if(NOT EXISTS "${imgui_dir}/imgui.cpp")
        message(FATAL_ERROR "Debug builds require git submodule update --init submodule/imgui")
    endif()
    target_compile_definitions(engine PUBLIC "$<$<CONFIG:Debug>:SLOP_DEBUG_OVERLAY>")
    target_include_directories(engine PRIVATE "$<$<CONFIG:Debug>:${imgui_dir}>")
    foreach(source IN ITEMS
            debug/debug_overlay.cpp
            ${imgui_dir}/imgui.cpp ${imgui_dir}/imgui_draw.cpp
            ${imgui_dir}/imgui_tables.cpp ${imgui_dir}/imgui_widgets.cpp
            ${imgui_dir}/backends/imgui_impl_sdl3.cpp
            ${imgui_dir}/backends/imgui_impl_sdlgpu3.cpp)
        target_sources(engine PRIVATE "$<$<CONFIG:Debug>:${source}>")
    endforeach()
endif()
