cmake_minimum_required(VERSION 3.24)
project(slop_engine LANGUAGES C CXX)

foreach(dependency IN ITEMS
        jolt/Build/CMakeLists.txt box2d/CMakeLists.txt miniaudio/CMakeLists.txt sdl/CMakeLists.txt glm/CMakeLists.txt flecs/CMakeLists.txt stb/stb_image.h stb/stb_truetype.h
        simdjson/CMakeLists.txt yaml-cpp/CMakeLists.txt cgltf/cgltf.h mikktspace/mikktspace.c spdlog/CMakeLists.txt
        slang/CMakeLists.txt slang/external/miniz/CMakeLists.txt)
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/submodule/${dependency}")
        message(FATAL_ERROR "Missing submodule/${dependency}. Follow the submodule setup in README.md")
    endif()
endforeach()

set(SDL_SHARED OFF)
set(SDL_STATIC ON)
set(SDL_GPU OFF)
set(SDL_TEST_LIBRARY OFF)
add_subdirectory(submodule/sdl EXCLUDE_FROM_ALL)

add_subdirectory(submodule/box2d EXCLUDE_FROM_ALL)

function(slop_add_jolt)
    set(OVERRIDE_CXX_FLAGS OFF)
    set(INTERPROCEDURAL_OPTIMIZATION OFF)
    set(ENABLE_ALL_WARNINGS OFF)
    set(ENABLE_INSTALL OFF)
    set(JPH_BUILD_SHARED_LIBS OFF)
    set(JPH_USE_DX12 OFF)
    set(JPH_USE_VK OFF)
    set(JPH_USE_MTL OFF)
    # The engine derives its collision filter from JPH::GroupFilter.
    set(CPP_RTTI_ENABLED ON)
    add_subdirectory(submodule/jolt/Build EXCLUDE_FROM_ALL)
endfunction()
slop_add_jolt()

set(MINIAUDIO_INSTALL OFF)
add_subdirectory(submodule/miniaudio EXCLUDE_FROM_ALL)

set(GLM_BUILD_LIBRARY OFF)
add_subdirectory(submodule/glm EXCLUDE_FROM_ALL)

# Editor and project modules must share Flecs' process-wide component IDs.
set(FLECS_SHARED ON)
set(FLECS_STATIC ON)
add_subdirectory(submodule/flecs EXCLUDE_FROM_ALL)
add_subdirectory(submodule/simdjson EXCLUDE_FROM_ALL)

function(slop_add_yaml)
    # yaml-cpp 0.8 declares CMake 3.4, which CMake 4 no longer accepts.
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    set(YAML_CPP_BUILD_TOOLS OFF)
    set(YAML_CPP_BUILD_TESTS OFF)
    set(YAML_CPP_BUILD_CONTRIB OFF)
    set(YAML_CPP_INSTALL OFF)
    add_subdirectory(submodule/yaml-cpp EXCLUDE_FROM_ALL)
endfunction()
slop_add_yaml()

function(slop_add_component_module target)
    add_library(${target} SHARED ${ARGN})
    slop_configure_target(${target})
    target_compile_features(${target} PRIVATE cxx_std_23)
    target_link_libraries(${target} PRIVATE flecs::flecs)
    # Keep the module path stable across build configurations.
    # Resolve Flecs from the host editor, never from a second build tree.
    set_target_properties(${target} PROPERTIES PREFIX "" SKIP_BUILD_RPATH ON WINDOWS_EXPORT_ALL_SYMBOLS ON
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/$<0:>"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/$<0:>")
endfunction()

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

function(slop_configure_target target)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

option(SLOP_BUILD_EDITOR "Build the Slop editor" ${PROJECT_IS_TOP_LEVEL})
include(cmake/Dawn.cmake)
add_subdirectory(engine)
slop_configure_target(engine)

option(SLOP_BUILD_NETWORK "Build the GameNetworkingSockets module" OFF)
if(SLOP_BUILD_NETWORK)
    add_subdirectory(engine/network)
endif()

function(slop_configure_game target)
    slop_configure_target(${target})
    target_link_libraries(${target} PRIVATE engine SDL3::SDL3-static)
    set(shader_sources ${ARGN})
    if("sprite.slang" IN_LIST shader_sources)
        list(APPEND shader_sources rectangle.slang)
        list(REMOVE_DUPLICATES shader_sources)
    endif()
    list(TRANSFORM shader_sources PREPEND "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/engine/renderer/shaders/")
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
        if(PROJECT_IS_TOP_LEVEL AND SLOP_BUILD_EDITOR AND NOT CMAKE_CURRENT_BINARY_DIR STREQUAL CMAKE_BINARY_DIR)
            add_custom_command(TARGET ${target} POST_BUILD
                COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                    "$<TARGET_FILE:flecs>" "$<TARGET_FILE_DIR:${target}>" VERBATIM)
        endif()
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

if(PROJECT_IS_TOP_LEVEL)
    if(SLOP_BUILD_EDITOR)
        add_subdirectory(editor)
    endif()
    option(SLOP_BUILD_TESTS "Build Slop regression tests" ON)
    if(SLOP_BUILD_TESTS)
        enable_testing()
        if(SLOP_BUILD_NETWORK)
            add_executable(slop_network_tests tests/network_tests.cpp)
            slop_configure_target(slop_network_tests)
            target_link_libraries(slop_network_tests PRIVATE slop_network)
            add_test(NAME slop.network COMMAND slop_network_tests)
            set_tests_properties(slop.network PROPERTIES TIMEOUT 20)
        endif()
        add_executable(slop_dawn_tests tests/dawn_tests.cpp)
        slop_configure_game(slop_dawn_tests triangle.slang quad.slang sprite.slang
            fullscreen.slang blur.slang mesh.slang mesh_limits.h mesh_surface.h mesh_normals.slang mesh_no_shadows.slang
            shadow.slang)
        add_test(NAME slop.dawn COMMAND slop_dawn_tests)
        add_executable(slop_ecs_tests tests/ecs_tests.cpp)
        slop_configure_target(slop_ecs_tests)
        target_link_libraries(slop_ecs_tests PRIVATE engine box2d::box2d Jolt::Jolt)
        add_test(NAME slop.ecs COMMAND slop_ecs_tests)

        add_executable(slop_audio_tests tests/audio_tests.cpp)
        slop_configure_target(slop_audio_tests)
        target_link_libraries(slop_audio_tests PRIVATE engine)
        add_test(NAME slop.audio COMMAND slop_audio_tests)

        add_executable(slop_serialization_tests tests/serialization_tests.cpp)
        slop_configure_target(slop_serialization_tests)
        target_link_libraries(slop_serialization_tests PRIVATE engine)
        add_test(NAME slop.serialization COMMAND slop_serialization_tests)
        set_tests_properties(slop.audio PROPERTIES SKIP_RETURN_CODE 77)
    endif()

    add_subdirectory(examples/rhi)
    add_subdirectory(examples/sandbox)
    add_subdirectory(examples/2d)
    add_subdirectory(examples/physics_2d)
    add_subdirectory(examples/physics_3d)
    add_subdirectory(examples/animation)
    add_subdirectory(examples/audio)
    add_subdirectory(examples/particles)
    add_subdirectory(examples/ui)
endif()
