add_executable(sandbox
    main.cpp
    camera_controller.h
    camera_controller.cpp
)
target_link_libraries(sandbox PRIVATE engine SDL3::SDL3-static)

set(output_dir "${CMAKE_CURRENT_BINARY_DIR}")
if(CMAKE_CONFIGURATION_TYPES)
    set(output_dir "${output_dir}/$<CONFIG>")
endif()
set(shader_source_dir "${PROJECT_SOURCE_DIR}/engine/renderer/shaders")
set(shader_dir "${output_dir}/shaders")

set(models
    "${CMAKE_CURRENT_SOURCE_DIR}/models/shader_ball.glb"
    "${CMAKE_CURRENT_SOURCE_DIR}/models/assembly.glb"
    "${CMAKE_CURRENT_SOURCE_DIR}/models/ground.glb"
)
set(model_outputs
    "${output_dir}/models/shader_ball.glb"
    "${output_dir}/models/assembly.glb"
    "${output_dir}/models/ground.glb"
)
add_custom_command(
    OUTPUT ${model_outputs}
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${output_dir}/models"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${models} "${output_dir}/models"
    DEPENDS ${models}
    VERBATIM
)
add_custom_target(sandbox_model DEPENDS ${model_outputs})
add_dependencies(sandbox sandbox_model)

set(shader_sources
    "${shader_source_dir}/mesh.slang"
    "${shader_source_dir}/shadow.slang"
    "${shader_source_dir}/mesh_limits.h"
)
add_custom_target(sandbox_shaders
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${shader_dir}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${shader_sources} "${shader_dir}"
    SOURCES ${shader_sources}
    VERBATIM
)
add_dependencies(sandbox sandbox_shaders)

if(WIN32)
    add_dependencies(sandbox copy-dxcompiler copy-dxil)
    add_custom_command(TARGET sandbox POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:slang>"
            "$<TARGET_FILE_DIR:slang>/dxcompiler.dll"
            "$<TARGET_FILE_DIR:slang>/dxil.dll"
            "$<TARGET_FILE_DIR:sandbox>"
        VERBATIM
    )
endif()
