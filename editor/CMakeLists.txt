set(imgui_dir "${PROJECT_SOURCE_DIR}/submodule/imgui")
if(NOT EXISTS "${imgui_dir}/imgui.cpp")
    message(FATAL_ERROR "Editor requires git submodule update --init submodule/imgui")
endif()

add_executable(editor
    main.cpp
    animation_editor.cpp
    animation_preview.cpp
    animation_tracks.cpp
    imgui_layer.cpp
    particle_editor.cpp
    scene_editor.cpp
    viewport_2d.cpp
    workspace.cpp
    ${imgui_dir}/imgui.cpp
    ${imgui_dir}/imgui_draw.cpp
    ${imgui_dir}/imgui_tables.cpp
    ${imgui_dir}/imgui_widgets.cpp
    ${imgui_dir}/misc/cpp/imgui_stdlib.cpp
    ${imgui_dir}/backends/imgui_impl_sdl3.cpp
    ${imgui_dir}/backends/imgui_impl_wgpu.cpp
)
target_include_directories(editor PRIVATE "${imgui_dir}")
slop_configure_game(editor sprite.slang)
target_link_libraries(editor PRIVATE dawn::webgpu_dawn)
target_compile_definitions(editor PRIVATE IMGUI_IMPL_WEBGPU_BACKEND_DAWN)
if(APPLE)
    # The WebGPU backend creates CAMetalLayer objects for native viewports.
    set_source_files_properties(${imgui_dir}/backends/imgui_impl_wgpu.cpp
        PROPERTIES COMPILE_OPTIONS "-x;objective-c++")
endif()
