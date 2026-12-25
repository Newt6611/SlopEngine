cmake_minimum_required(VERSION 3.24)
project(slop_engine LANGUAGES C CXX)

foreach(dependency IN ITEMS
        sdl/CMakeLists.txt glm/CMakeLists.txt entt/CMakeLists.txt stb/stb_image.h stb/stb_truetype.h
        json/CMakeLists.txt cgltf/cgltf.h mikktspace/mikktspace.c spdlog/CMakeLists.txt
        slang/CMakeLists.txt slang/external/miniz/CMakeLists.txt)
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
add_subdirectory(submodule/json EXCLUDE_FROM_ALL)

set(SPDLOG_USE_STD_FORMAT ON)
add_subdirectory(submodule/spdlog EXCLUDE_FROM_ALL)

add_library(stb_headers INTERFACE)
target_include_directories(stb_headers SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/submodule/stb")

add_library(cgltf INTERFACE)
target_include_directories(cgltf SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/submodule/cgltf")

add_library(mikktspace STATIC submodule/mikktspace/mikktspace.c)
target_include_directories(mikktspace SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/submodule/mikktspace")

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Build the Slang compiler library without the CLI, sample apps or download-only tools.
set(SLANG_SLANG_LLVM_FLAVOR DISABLE CACHE STRING "")
set(SLANG_EXCLUDE_TINT ON)
if(NOT WIN32)
    set(SLANG_ENABLE_DXIL OFF)
endif()
set(SLANG_ENABLE_GFX OFF)
set(SLANG_ENABLE_SLANG_RHI OFF)
set(SLANG_ENABLE_SLANG_GLSLANG OFF)
set(SLANG_ENABLE_SLANGC OFF)
set(SLANG_ENABLE_SLANGI OFF)
set(SLANG_ENABLE_SLANGRT OFF)
set(SLANG_ENABLE_REPLAYER OFF)
set(SLANG_ENABLE_SLANGD OFF)
set(SLANG_ENABLE_TESTS OFF)
set(SLANG_ENABLE_EXAMPLES OFF)
add_subdirectory(submodule/slang EXCLUDE_FROM_ALL)
set_target_properties(slang-dispatcher PROPERTIES EXCLUDE_FROM_ALL ON)

add_subdirectory(engine)
function(configure_example target)
    target_link_libraries(${target} PRIVATE engine SDL3::SDL3-static)
    set(shader_sources ${ARGN})
    list(TRANSFORM shader_sources PREPEND "${PROJECT_SOURCE_DIR}/engine/renderer/shaders/")
    set(shader_dir "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/shaders")
    if(NOT CMAKE_CONFIGURATION_TYPES)
        set(shader_dir "${CMAKE_CURRENT_BINARY_DIR}/shaders")
    endif()
    add_custom_target(${target}_shaders
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${shader_dir}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${shader_sources} "${shader_dir}"
        SOURCES ${shader_sources}
        VERBATIM
    )
    add_dependencies(${target} ${target}_shaders)

    if(WIN32)
        add_dependencies(${target} copy-dxcompiler copy-dxil)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "$<TARGET_FILE:slang>"
                "$<TARGET_FILE_DIR:slang>/dxcompiler.dll"
                "$<TARGET_FILE_DIR:slang>/dxil.dll"
                "$<TARGET_FILE_DIR:${target}>"
            VERBATIM
        )
    endif()
endfunction()

add_subdirectory(sandbox)
add_subdirectory(examples/2d)
add_subdirectory(examples/ui)
set(project_targets engine sandbox example_2d ui_example)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/games/bravrook/CMakeLists.txt")
    add_subdirectory(games/bravrook EXCLUDE_FROM_ALL)
    list(APPEND project_targets bravrook)
endif()

foreach(target IN LISTS project_targets)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
