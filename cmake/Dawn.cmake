foreach(dependency IN ITEMS CMakeLists.txt third_party/abseil-cpp/CMakeLists.txt
        third_party/spirv-headers/src/CMakeLists.txt third_party/jinja2/__init__.py
        third_party/markupsafe/__init__.py)
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/submodule/dawn/${dependency}")
        message(FATAL_ERROR "Missing submodule/dawn/${dependency}. Follow the submodule setup in README.md or use -DSLOP_ENABLE_DAWN=OFF")
    endif()
endforeach()

set(DAWN_BUILD_SAMPLES OFF)
set(DAWN_BUILD_TESTS OFF)
set(DAWN_BUILD_PROTOBUF OFF)
set(DAWN_USE_GLFW OFF)
set(TINT_BUILD_CMD_TOOLS OFF)
set(TINT_BUILD_TESTS OFF)
add_subdirectory(submodule/dawn EXCLUDE_FROM_ALL)
