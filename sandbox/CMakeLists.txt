add_executable(sandbox main.cpp)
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

set(asset_outputs)
foreach(asset IN ITEMS textures/checker.png models/assembly.glb)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/${asset}")
    set(output "${output_dir}/${asset}")
    get_filename_component(directory "${asset}" DIRECTORY)
    add_custom_command(
        OUTPUT "${output}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${output_dir}/${directory}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${source}" "${output}"
        DEPENDS "${source}"
        VERBATIM
    )
    list(APPEND asset_outputs "${output}")
endforeach()
add_custom_target(sandbox_assets DEPENDS ${asset_outputs})
add_dependencies(sandbox sandbox_assets)

function(compile_mesh_shader stage profile entry_point)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/shaders/mesh.hlsl")
    set(output "${shader_dir}/mesh.${stage}")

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

    add_custom_target(mesh_${stage} DEPENDS ${outputs})
    add_dependencies(sandbox mesh_${stage})
endfunction()

compile_mesh_shader(vert vs_6_0 vertex_main)
compile_mesh_shader(frag ps_6_0 fragment_main)
