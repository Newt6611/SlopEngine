# Component modules sample clips without linking a second Flecs runtime.
add_library(slop_animation STATIC assets/animation_clip.cpp core/logger.cpp)
slop_configure_target(slop_animation)
set_target_properties(slop_animation PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(slop_animation PUBLIC "${PROJECT_SOURCE_DIR}")
target_compile_features(slop_animation PUBLIC cxx_std_23)
target_link_libraries(slop_animation PUBLIC glm::glm PRIVATE spdlog::spdlog)

add_library(engine STATIC
    app/project.h
    app/app.h
    app/app.cpp
    audio/audio_bus.h
    audio/audio_system.h
    audio/audio_system.cpp
    assets/easing.h
    assets/particle_definition_2d.h
    serialization/animation_serializer.h
    serialization/particle_serializer.h
    serialization/component_registry.cpp
    serialization/component_registry.h
    serialization/scene_data.h
    serialization/prefab.cpp
    serialization/prefab.h
    serialization/slop_file.cpp
    serialization/slop_file.h
    assets/animation_clip.h
    assets/animation_library.h
    assets/animation_library.cpp
    assets/sprite_animation_clip.h
    assets/sprite_animation_clip.cpp
    assets/sprite_animation_library.h
    assets/sprite_animation_library.cpp
    assets/scene.h
    assets/scene.cpp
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
    rhi/dawn/dawn_device.h
    rhi/dawn/dawn_device.cpp
    rhi/dawn/dawn_swapchain.h
    rhi/dawn/dawn_swapchain.cpp
    rhi/dawn/dawn_buffer.h
    rhi/dawn/dawn_buffer.cpp
    rhi/dawn/dawn_texture.h
    rhi/dawn/dawn_texture.cpp
    rhi/dawn/dawn_command_buffer.cpp
    rhi/dawn/dawn_graphics_pipeline.h
    rhi/dawn/dawn_graphics_pipeline.cpp
    rhi/transfer_buffer.h
    rhi/swapchain.h
    rhi/sampler.h
    rhi/texture.h
    rhi/copy_pass.h
    rhi/command_buffer.h
    rhi/shader.h
    rhi/graphics_pipeline.h
    rhi/render_pass.h
    rhi/vertex_buffer.h
    rhi/index_buffer.h
)

target_compile_features(engine PUBLIC cxx_std_23)
target_include_directories(engine PUBLIC "${PROJECT_SOURCE_DIR}")
if(PROJECT_IS_TOP_LEVEL AND SLOP_BUILD_EDITOR)
    target_link_libraries(engine PUBLIC flecs::flecs)
    if(WIN32)
        set_target_properties(flecs PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
    endif()
else()
    target_link_libraries(engine PUBLIC flecs::flecs_static)
endif()
target_link_libraries(engine PUBLIC glm::glm slop_animation PRIVATE dawn::webgpu_dawn miniaudio miniaudio_common_options simdjson::simdjson slang SDL3::SDL3-static stb_headers cgltf mikktspace spdlog::spdlog)
target_compile_definitions(engine PUBLIC GLM_FORCE_DEPTH_ZERO_TO_ONE)
