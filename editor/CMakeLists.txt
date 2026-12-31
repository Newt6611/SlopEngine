set(imgui_dir "${PROJECT_SOURCE_DIR}/submodule/imgui")
set(imguizmo_dir "${PROJECT_SOURCE_DIR}/submodule/imguizmo/src")
if(NOT EXISTS "${imgui_dir}/imgui.cpp" OR NOT EXISTS "${imguizmo_dir}/ImGuizmo.cpp")
    message(FATAL_ERROR "Editor requires git submodule update --init submodule/imgui submodule/imguizmo")
endif()

add_library(slop_editor STATIC
    editor.cpp
    editor.h
    audio_cue_preview.cpp
    audio_cue_preview.h
    animation_editor.cpp
    animation_preview.cpp
    animation_tracks.cpp
    imgui_layer.cpp
    particle_editor.cpp
    picking_pass.cpp
    picking_pass.h
    prefab_editor.cpp
    prefab_editor.h
    scene_editor.cpp
    viewport_2d.cpp
    viewport_3d.cpp
    collider_overlay.cpp
    viewport_input.cpp
    viewport_input.h
    workspace.cpp
    ${imguizmo_dir}/ImGuizmo.cpp
    ${imgui_dir}/imgui.cpp
    ${imgui_dir}/imgui_draw.cpp
    ${imgui_dir}/imgui_tables.cpp
    ${imgui_dir}/imgui_widgets.cpp
    ${imgui_dir}/misc/cpp/imgui_stdlib.cpp
    ${imgui_dir}/backends/imgui_impl_sdl3.cpp
    ${imgui_dir}/backends/imgui_impl_wgpu.cpp
)
slop_configure_target(slop_editor)
target_include_directories(slop_editor PRIVATE "${imgui_dir}" "${imguizmo_dir}")
target_link_libraries(slop_editor PUBLIC engine PRIVATE SDL3::SDL3-static dawn::webgpu_dawn)
target_compile_definitions(slop_editor PRIVATE IMGUI_IMPL_WEBGPU_BACKEND_DAWN
    SLOP_MODULE_SUFFIX="${CMAKE_SHARED_LIBRARY_SUFFIX}")
if(APPLE)
    # The WebGPU backend creates CAMetalLayer objects for native viewports.
    set_source_files_properties(${imgui_dir}/backends/imgui_impl_wgpu.cpp
        PROPERTIES COMPILE_OPTIONS "-x;objective-c++")
endif()

add_executable(editor main.cpp)
target_link_libraries(editor PRIVATE slop_editor)
if(APPLE)
    # Native game modules can use engine APIs the editor itself never calls.
    target_link_options(editor PRIVATE "LINKER:-force_load,$<TARGET_FILE:engine>" "LINKER:-export_dynamic")
endif()
slop_configure_game(editor sprite.slang fullscreen.slang mesh.slang shadow.slang mesh_limits.h mesh_surface.h)
add_custom_command(TARGET editor_shaders POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/picking.slang"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/mesh_picking.slang"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/outline.slang" "$<TARGET_FILE_DIR:editor>/shaders/"
    VERBATIM
)
