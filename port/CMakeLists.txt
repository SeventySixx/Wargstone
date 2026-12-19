# Programma nativo. Solo qui si usa SDL3: senza, il resto del progetto si compila e si prova lo stesso.
find_package(SDL3 CONFIG QUIET)
if(NOT SDL3_FOUND)
    message(STATUS "SDL3 non trovata: il programma nativo non si compila (docs/TOOLS.md)")
    return()
endif()

add_executable(wargstone main.cpp Graphics.cpp HeroPanel.cpp Battle.cpp Audio.cpp Lists.cpp Campaign.cpp MapView.cpp Puzzle.cpp Scene.cpp Effects.cpp Tutorial.cpp Movies.cpp SettingsOverlay.cpp PcSave.cpp Remaster.cpp Install.cpp Setup.cpp)
if(WIN32)
    enable_language(RC)
    target_sources(wargstone PRIVATE assets/wargstone.rc)
endif()
target_link_libraries(wargstone PRIVATE wargstone_decomp SDL3::SDL3)
# Niente finestra di console; l'uscita di `--keys -` e i messaggi si leggono ancora se rediretti.
set_target_properties(wargstone PROPERTIES WIN32_EXECUTABLE TRUE)
# libchdr (third_party/README.md): legge le immagini .chd al primo avvio.
set(CHDR_WANT_TESTS OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_SOURCE_DIR}/third_party/libchdr ${CMAKE_BINARY_DIR}/libchdr EXCLUDE_FROM_ALL)
target_link_libraries(wargstone PRIVATE chdr-static)
if(WIN32)
    target_link_libraries(wargstone PRIVATE gdi32)  # il testo della finestra del primo avvio (Setup.cpp)
    target_link_libraries(wargstone PRIVATE bcrypt)  # SHA-256 dello strumento scaricato (Remaster.cpp)
endif()
target_compile_options(wargstone PRIVATE -Wall -Wextra)
add_custom_command(TARGET wargstone POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:SDL3::SDL3> $<TARGET_FILE_DIR:wargstone>)
# Il logo del menu F1.
add_custom_command(TARGET wargstone POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/assets/logo.png
            $<TARGET_FILE_DIR:wargstone>/logo.png)
