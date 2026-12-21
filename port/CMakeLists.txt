# Native program. Only here is SDL3 used: without it, the rest of the project builds and tests all the same.
find_package(SDL3 CONFIG QUIET)
if(NOT SDL3_FOUND)
    message(STATUS "SDL3 not found: the native program is not built (docs/public/TECHNICAL_NOTES.md)")
    return()
endif()

add_executable(wargstone main.cpp Graphics.cpp HeroPanel.cpp Battle.cpp Audio.cpp Lists.cpp Campaign.cpp MapView.cpp Puzzle.cpp Scene.cpp Effects.cpp Tutorial.cpp Movies.cpp SettingsOverlay.cpp PcSave.cpp Remaster.cpp Install.cpp Setup.cpp Credits.cpp Log.cpp Prepare.cpp)
target_compile_definitions(wargstone PRIVATE WARGSTONE_VERSION="${PROJECT_VERSION}")
if(WIN32)
    enable_language(RC)
    target_sources(wargstone PRIVATE assets/wargstone.rc)
endif()
target_link_libraries(wargstone PRIVATE wargstone_decomp SDL3::SDL3)
# No console window; the output of `--keys -` and the messages can still be read if redirected.
set_target_properties(wargstone PROPERTIES WIN32_EXECUTABLE TRUE)
# libchdr (third_party/README.md): reads the .chd images on first run.
set(CHDR_WANT_TESTS OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_SOURCE_DIR}/third_party/libchdr ${CMAKE_BINARY_DIR}/libchdr EXCLUDE_FROM_ALL)
target_link_libraries(wargstone PRIVATE chdr-static)
if(WIN32)
    target_link_libraries(wargstone PRIVATE gdi32)  # the text of the first-run window (Setup.cpp)
endif()
target_compile_options(wargstone PRIVATE -Wall -Wextra)
add_custom_command(TARGET wargstone POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:SDL3::SDL3> $<TARGET_FILE_DIR:wargstone>)
# The logo of the F1 menu.
add_custom_command(TARGET wargstone POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/assets/logo.png
            $<TARGET_FILE_DIR:wargstone>/logo.png)

add_executable(test_key_caps ${CMAKE_SOURCE_DIR}/tests/test_key_caps.cpp)
target_include_directories(test_key_caps PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(test_key_caps PRIVATE wargstone_decomp SDL3::SDL3)
add_test(NAME key_caps COMMAND test_key_caps)
