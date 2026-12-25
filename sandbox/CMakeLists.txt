add_executable(sandbox
    main.cpp
    camera_controller.h
    camera_controller.cpp
)
slop_configure_game(sandbox
    sprite.slang
    mesh.slang
    shadow.slang
    mesh_limits.h
)

set(output_dir "${CMAKE_CURRENT_BINARY_DIR}")
if(CMAKE_CONFIGURATION_TYPES)
    set(output_dir "${output_dir}/$<CONFIG>")
endif()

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
