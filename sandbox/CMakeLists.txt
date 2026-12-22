add_executable(sandbox main.cpp)
target_link_libraries(sandbox PRIVATE engine SDL3::SDL3-static)

file(GENERATE
    OUTPUT "$<TARGET_FILE_DIR:sandbox>/shaders/triangle.metal"
    INPUT "${CMAKE_CURRENT_SOURCE_DIR}/shaders/triangle.metal"
)
