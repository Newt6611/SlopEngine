add_executable(physics_3d_example main.cpp)
slop_configure_game(physics_3d_example
    sprite.slang
    mesh.slang
    shadow.slang
    mesh_limits.h
    mesh_surface.h
)

set(models
    "${CMAKE_CURRENT_SOURCE_DIR}/models/ball.glb"
    "${CMAKE_CURRENT_SOURCE_DIR}/models/crate.glb"
    "${CMAKE_CURRENT_SOURCE_DIR}/models/deck.glb"
    "${CMAKE_CURRENT_SOURCE_DIR}/models/lift.glb"
)
add_custom_target(physics_3d_models
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:physics_3d_example>/models"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${models} "$<TARGET_FILE_DIR:physics_3d_example>/models"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/playground.slop" "$<TARGET_FILE_DIR:physics_3d_example>/playground.slop"
    SOURCES ${models} playground.slop
    VERBATIM
)
add_dependencies(physics_3d_example physics_3d_models)
