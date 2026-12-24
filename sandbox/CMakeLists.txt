add_executable(sandbox
    main.cpp
    camera_controller.h
    camera_controller.cpp
)
target_link_libraries(sandbox PRIVATE engine SDL3::SDL3-static)

find_program(dxc_executable NAMES dxc HINTS "$ENV{VULKAN_SDK}/bin" REQUIRED)
if(APPLE)
    find_program(spirv_cross_executable NAMES spirv-cross HINTS "$ENV{VULKAN_SDK}/bin" REQUIRED)
endif()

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

function(CompileShader name stage profile entry_point)
    set(source "${shader_source_dir}/${name}.hlsl")
    set(output "${shader_dir}/${name}.${stage}")

    # Vulkan consumes SPIR-V directly. On Metal it is the input to SPIRV-Cross.
    add_custom_command(
        OUTPUT "${output}.spv"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${shader_dir}"
        COMMAND "${dxc_executable}" -spirv -T "${profile}" -E "${entry_point}"
                -Fo "${output}.spv" "${source}"
        DEPENDS "${source}" "${shader_source_dir}/mesh_limits.h"
        VERBATIM
    )
    set(outputs "${output}.spv")

    if(APPLE)
        add_custom_command(
            OUTPUT "${output}.msl"
            COMMAND "${spirv_cross_executable}" "${output}.spv" --msl --msl-version 20100
                    --output "${output}.msl"
            DEPENDS "${output}.spv"
            VERBATIM
        )
        list(APPEND outputs "${output}.msl")
    elseif(WIN32)
        add_custom_command(
            OUTPUT "${output}.dxil"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${shader_dir}"
            COMMAND "${dxc_executable}" -T "${profile}" -E "${entry_point}"
                    -Fo "${output}.dxil" "${source}"
            DEPENDS "${source}" "${shader_source_dir}/mesh_limits.h"
            VERBATIM
        )
        list(APPEND outputs "${output}.dxil")
    endif()

    add_custom_target(${name}_${stage} DEPENDS ${outputs})
    add_dependencies(sandbox ${name}_${stage})
endfunction()

CompileShader(mesh vert vs_6_0 VertexMain)
CompileShader(mesh frag ps_6_0 FragmentMain)
CompileShader(shadow vert vs_6_0 VertexMain)
CompileShader(shadow frag ps_6_0 FragmentMain)
