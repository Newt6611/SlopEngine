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
set(shader_dir "${output_dir}/shaders")

set(model "${CMAKE_CURRENT_SOURCE_DIR}/models/assembly.glb")
set(model_output "${output_dir}/models/assembly.glb")
add_custom_command(
    OUTPUT "${model_output}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${output_dir}/models"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${model}" "${model_output}"
    DEPENDS "${model}"
    VERBATIM
)
add_custom_target(sandbox_model DEPENDS "${model_output}")
add_dependencies(sandbox sandbox_model)

function(CompileMeshShader stage profile entry_point)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/shaders/mesh.hlsl")
    set(output "${shader_dir}/mesh.${stage}")

    # Vulkan consumes SPIR-V directly. On Metal it is the input to SPIRV-Cross.
    add_custom_command(
        OUTPUT "${output}.spv"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${shader_dir}"
        COMMAND "${dxc_executable}" -spirv -T "${profile}" -E "${entry_point}"
                -Fo "${output}.spv" "${source}"
        DEPENDS "${source}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/mesh_limits.h"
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
            DEPENDS "${source}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/mesh_limits.h"
            VERBATIM
        )
        list(APPEND outputs "${output}.dxil")
    endif()

    add_custom_target(mesh_${stage} DEPENDS ${outputs})
    add_dependencies(sandbox mesh_${stage})
endfunction()

CompileMeshShader(vert vs_6_0 VertexMain)
CompileMeshShader(frag ps_6_0 FragmentMain)
