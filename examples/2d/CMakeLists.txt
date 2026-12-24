add_executable(example_2d main.cpp)
configure_example(example_2d sprite.slang)

add_custom_target(example_2d_textures
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:example_2d>/textures"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${PROJECT_SOURCE_DIR}/sandbox/textures/checker.png"
        "$<TARGET_FILE_DIR:example_2d>/textures"
    VERBATIM
)
add_dependencies(example_2d example_2d_textures)
