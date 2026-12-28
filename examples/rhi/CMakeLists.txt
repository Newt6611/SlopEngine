add_executable(rhi_example main.cpp)
slop_configure_game(rhi_example triangle.slang quad.slang sprite.slang mesh.slang mesh_limits.h mesh_surface.h mesh_normals.slang mesh_no_shadows.slang)

add_custom_target(rhi_model
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:rhi_example>/models"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/../sandbox/models/assembly.glb"
        "${CMAKE_CURRENT_SOURCE_DIR}/../sandbox/models/shader_ball.glb"
        "$<TARGET_FILE_DIR:rhi_example>/models"
    VERBATIM
)
add_dependencies(rhi_example rhi_model)
