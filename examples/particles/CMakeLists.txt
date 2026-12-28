add_executable(particles_example main.cpp)
slop_configure_game(particles_example sprite.slang fullscreen.slang blur.slang)

add_custom_target(particles_assets
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:particles_example>/fonts"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/../ui/fonts/nunito.ttf"
        "${CMAKE_CURRENT_SOURCE_DIR}/../ui/fonts/ofl.txt"
        "$<TARGET_FILE_DIR:particles_example>/fonts"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:particles_example>/shaders"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/../2d/shaders/bright_pass.slang"
        "${CMAKE_CURRENT_SOURCE_DIR}/../2d/shaders/bloom.slang"
        "$<TARGET_FILE_DIR:particles_example>/shaders"
    VERBATIM
)
add_dependencies(particles_example particles_assets)
