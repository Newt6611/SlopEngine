add_executable(physics_3d_example main.cpp game_module.cpp game_module.h)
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

if(SLOP_BUILD_EDITOR)
    slop_add_component_module(playground_module game_module.cpp game_module.h)
    target_include_directories(playground_module PRIVATE "${PROJECT_SOURCE_DIR}")
    target_link_libraries(playground_module PRIVATE glm::glm)
    target_compile_definitions(playground_module PRIVATE GLM_FORCE_DEPTH_ZERO_TO_ONE)
    # Keep the module, manifest and staged assets together on multi-config generators too.
    set_target_properties(playground_module PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    file(GENERATE OUTPUT "$<TARGET_FILE_DIR:physics_3d_example>/physics_3d.slop"
        INPUT "${CMAKE_CURRENT_SOURCE_DIR}/physics_3d.slop.in")
    add_dependencies(playground_module physics_3d_models)
    add_dependencies(physics_3d_example playground_module)
endif()
