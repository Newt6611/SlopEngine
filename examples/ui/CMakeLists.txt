add_executable(ui_example main.cpp)
slop_configure_game(ui_example sprite.slang)

add_custom_target(ui_example_fonts
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:ui_example>/fonts"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/fonts/nunito.ttf"
        "${CMAKE_CURRENT_SOURCE_DIR}/fonts/ofl.txt"
        "$<TARGET_FILE_DIR:ui_example>/fonts"
    VERBATIM
)
add_dependencies(ui_example ui_example_fonts)
