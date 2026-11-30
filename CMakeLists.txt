cmake_minimum_required(VERSION 3.24)
project(Strata VERSION 1.0.0 LANGUAGES C CXX)

find_package(SDL2 2.0.18 QUIET CONFIG)
if(NOT TARGET SDL2::SDL2 AND NOT TARGET SDL2::SDL2-static)
    include(FetchContent)
    set(SDL_SHARED OFF CACHE BOOL "Build shared SDL2")
    set(SDL_STATIC ON CACHE BOOL "Build static SDL2")
    set(SDL_TEST OFF CACHE BOOL "Build SDL2 tests")
    set(SDL_TESTS OFF CACHE BOOL "Build SDL2 test programs")
    set(SDL_INSTALL OFF CACHE BOOL "Install SDL2 dependencies")
    FetchContent_Declare(SDL2
        URL https://codeload.github.com/libsdl-org/SDL/tar.gz/refs/tags/release-2.32.10
        URL_HASH SHA256=03f9d7c191a837525c9cda6406af2f2e48be02b5e7eb03d949cc9f1e9ca41c8b)
    FetchContent_MakeAvailable(SDL2)
endif()

add_library(strata_world STATIC world.cpp)
target_compile_features(strata_world PUBLIC cxx_std_20)

add_executable(strata main.cpp resources.cpp)
add_custom_target(strata_assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:strata>/assets"
    VERBATIM)
add_dependencies(strata strata_assets)
target_link_libraries(strata PRIVATE strata_world)
if(TARGET SDL2::SDL2)
    target_link_libraries(strata PRIVATE SDL2::SDL2)
else()
    target_link_libraries(strata PRIVATE SDL2::SDL2-static)
endif()
install(TARGETS strata RUNTIME DESTINATION .)
install(DIRECTORY assets DESTINATION .)
install(FILES README.md DESTINATION .)

if(WIN32 AND TARGET SDL2::SDL2)
    get_target_property(sdl_type SDL2::SDL2 TYPE)
    if(sdl_type STREQUAL "SHARED_LIBRARY")
        add_custom_command(TARGET strata POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:SDL2::SDL2> $<TARGET_FILE_DIR:strata>)
        install(FILES $<TARGET_FILE:SDL2::SDL2> DESTINATION .)
    endif()
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(strata_world_test world_test.cpp)
    target_link_libraries(strata_world_test PRIVATE strata_world)
    add_test(NAME world COMMAND strata_world_test)
    add_test(NAME headless_render COMMAND strata --smoke-test)
    set_tests_properties(headless_render PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
endif()
