add_executable(sandbox main.cpp)
target_link_libraries(sandbox PRIVATE engine SDL3::SDL3-static)

find_program(dxc_executable NAMES dxc HINTS "$ENV{VULKAN_SDK}/bin" REQUIRED)
if(APPLE)
    find_program(spirv_cross_executable NAMES spirv-cross HINTS "$ENV{VULKAN_SDK}/bin" REQUIRED)
endif()

set(shader_dir "${CMAKE_CURRENT_BINARY_DIR}/shaders")
if(CMAKE_CONFIGURATION_TYPES)
    set(shader_dir "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/shaders")
endif()

function(compile_cube_shader stage profile entry_point)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/shaders/cube.hlsl")
    set(output "${shader_dir}/cube.${stage}")

    # Vulkan consumes SPIR-V directly. On Metal it is the input to SPIRV-Cross.
    add_custom_command(
        OUTPUT "${output}.spv"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${shader_dir}"
        COMMAND "${dxc_executable}" -spirv -T "${profile}" -E "${entry_point}"
                -Fo "${output}.spv" "${source}"
        DEPENDS "${source}"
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
            DEPENDS "${source}"
            VERBATIM
        )
        list(APPEND outputs "${output}.dxil")
    endif()

    add_custom_target(cube_${stage} DEPENDS ${outputs})
    add_dependencies(sandbox cube_${stage})
endfunction()

compile_cube_shader(vert vs_6_0 vertex_main)
compile_cube_shader(frag ps_6_0 fragment_main)
