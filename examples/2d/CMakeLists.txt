add_executable(example_2d main.cpp)
slop_configure_game(example_2d sprite.slang fullscreen.slang blur.slang)

add_custom_target(example_2d_assets
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:example_2d>/textures"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/textures/tiny_dungeon.png"
        "$<TARGET_FILE_DIR:example_2d>/textures"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:example_2d>/shaders"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/bloom.slang"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/bright_pass.slang"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/grayscale.slang"
        "$<TARGET_FILE_DIR:example_2d>/shaders"
    VERBATIM
)
add_dependencies(example_2d example_2d_assets)
