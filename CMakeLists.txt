cmake_minimum_required(VERSION 3.24)
project(slop_engine LANGUAGES C CXX)

foreach(dependency IN ITEMS sdl/CMakeLists.txt glm/CMakeLists.txt entt/CMakeLists.txt stb/stb_image.h cgltf/cgltf.h mikktspace/mikktspace.c spdlog/CMakeLists.txt)
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/submodule/${dependency}")
        message(FATAL_ERROR "Missing submodule/${dependency}. Run git submodule update --init --recursive")
    endif()
endforeach()

set(SDL_SHARED OFF)
set(SDL_STATIC ON)
set(SDL_TEST_LIBRARY OFF)
add_subdirectory(submodule/sdl EXCLUDE_FROM_ALL)

set(GLM_BUILD_LIBRARY OFF)
add_subdirectory(submodule/glm EXCLUDE_FROM_ALL)

add_subdirectory(submodule/entt EXCLUDE_FROM_ALL)

set(SPDLOG_USE_STD_FORMAT ON)
add_subdirectory(submodule/spdlog EXCLUDE_FROM_ALL)

add_library(stb_image INTERFACE)
target_include_directories(stb_image SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/submodule/stb")

add_library(cgltf INTERFACE)
target_include_directories(cgltf SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/submodule/cgltf")

add_library(mikktspace STATIC submodule/mikktspace/mikktspace.c)
target_include_directories(mikktspace SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/submodule/mikktspace")

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_subdirectory(engine)
add_subdirectory(sandbox)

foreach(target IN ITEMS engine sandbox)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
