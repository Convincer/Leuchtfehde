cmake_minimum_required(VERSION 3.20)
project(Leuchtfehde LANGUAGES C)
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(lf_core STATIC
    core/ai.c
    core/app.c
    core/board.c
    core/combat.c
    core/drag.c
    core/game.c
    core/generate.c
    core/progress.c
    content/assets.c
    content/save.c
    audio/effects.c
    graphics/view.c
    ui/menu.c
)
target_include_directories(lf_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

if(UNIX)
    target_link_libraries(lf_core PUBLIC m)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(lf_menu_tests ../tests/menu_test.c)
    target_link_libraries(lf_menu_tests PRIVATE lf_core)
    add_test(NAME menu COMMAND lf_menu_tests)
    add_executable(lf_progress_tests ../tests/progress_test.c)
    target_link_libraries(lf_progress_tests PRIVATE lf_core)
    add_test(NAME progress COMMAND lf_progress_tests)
    add_test(NAME fixed_levels COMMAND lf_progress_tests
             "${CMAKE_CURRENT_SOURCE_DIR}/../assets/leuchtfehde.lfa")
    add_executable(lf_ai_tests ../tests/ai_test.c)
    target_link_libraries(lf_ai_tests PRIVATE lf_core)
    add_test(NAME ai COMMAND lf_ai_tests)
    add_executable(lf_game_tests ../tests/game_test.c)
    target_link_libraries(lf_game_tests PRIVATE lf_core)
    add_test(NAME game COMMAND lf_game_tests)
    add_executable(lf_board_tests ../tests/board_test.c)
    target_link_libraries(lf_board_tests PRIVATE lf_core)
    add_test(NAME board COMMAND lf_board_tests)
    add_executable(lf_tests ../tests/app_test.c)
    target_link_libraries(lf_tests PRIVATE lf_core)
    add_test(NAME app COMMAND lf_tests)
    add_executable(lf_asset_tests ../tests/assets_test.c)
    target_link_libraries(lf_asset_tests PRIVATE lf_core)
    add_test(NAME assets COMMAND lf_asset_tests)
    add_test(NAME game_data COMMAND lf_asset_tests
             "${CMAKE_CURRENT_SOURCE_DIR}/../assets/leuchtfehde.lfa")
    add_test(NAME backend_boundary COMMAND ${CMAKE_COMMAND}
             -P ${CMAKE_CURRENT_SOURCE_DIR}/../tests/check_headers.cmake)
endif()

option(LF_BUILD_SDL3 "Build the SDL3 desktop host" OFF)
if(LF_BUILD_SDL3)
    find_package(SDL3 3.2 CONFIG REQUIRED COMPONENTS SDL3-shared)
    find_package(Freetype REQUIRED)
    add_library(lf_screen STATIC
        platform/board_screen.c
        platform/input.c
        platform/profile.c
        platform/sdl3/artwork.c
        platform/sdl3/audio.c
        platform/sdl3/font.c
        platform/sdl3/startup.c
        platform/sdl3/textures.c
    )
    target_include_directories(lf_screen PUBLIC platform/sdl3)
    target_compile_definitions(lf_screen PUBLIC $<$<CONFIG:Debug>:LF_DEBUG>)
    target_link_libraries(lf_screen PUBLIC lf_core Freetype::Freetype SDL3::SDL3-shared)
    add_executable(Leuchtfehde platform/sdl3/main.c)
    set_target_properties(Leuchtfehde PROPERTIES WIN32_EXECUTABLE "$<NOT:$<CONFIG:Debug>>")
    target_link_libraries(Leuchtfehde PRIVATE lf_screen)
    if(BUILD_TESTING)
        add_executable(lf_ui_walk platform/sdl3/ui_walk.c)
        target_link_libraries(lf_ui_walk PRIVATE lf_screen)
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../assets/leuchtfehde.lfa")
            add_test(NAME ui_walk COMMAND lf_ui_walk)
            set_tests_properties(ui_walk PROPERTIES
                WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/.."
                ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=missing")
            if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../assets/pulse.wav")
                add_test(NAME startup COMMAND lf_ui_walk --startup)
                set_tests_properties(startup PROPERTIES
                    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/.."
                    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy"
                    TIMEOUT 60)
                add_test(NAME audio COMMAND lf_ui_walk "${CMAKE_CURRENT_BINARY_DIR}/sound-test.txt")
                set_tests_properties(audio PROPERTIES
                    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/.."
                    ENVIRONMENT "SDL_AUDIO_DRIVER=dummy")
            endif()
        endif()
    endif()
    if(WIN32)
        add_custom_command(TARGET Leuchtfehde POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:SDL3::SDL3-shared> $<TARGET_FILE_DIR:Leuchtfehde>
            VERBATIM)
    endif()
endif()
