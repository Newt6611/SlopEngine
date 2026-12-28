add_executable(rhi_example main.cpp)
slop_configure_target(rhi_example)
target_link_libraries(rhi_example PRIVATE engine SDL3::SDL3-static)
