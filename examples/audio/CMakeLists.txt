add_executable(audio_example main.cpp)
slop_configure_target(audio_example)
target_link_libraries(audio_example PRIVATE engine)
