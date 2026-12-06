cmake_minimum_required(VERSION 3.20)
project(Wargstone LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Lua 5.0.2, la versione usata dal gioco, con numeri in precisione singola (third_party/README.md).
set(LUA_DIR third_party/lua-5.0.2)
file(GLOB LUA_SOURCES ${LUA_DIR}/src/*.c ${LUA_DIR}/src/lib/*.c)
list(FILTER LUA_SOURCES EXCLUDE REGEX "ltests\\.c$")
add_library(lua502 STATIC ${LUA_SOURCES})
target_include_directories(lua502 PUBLIC ${LUA_DIR}/include PRIVATE ${LUA_DIR}/src)
target_compile_definitions(lua502 PUBLIC LUA_NUMBER=float [=[LUA_NUMBER_SCAN="%f"]=])
target_compile_options(lua502 PRIVATE -w)

add_library(wargstone_decomp STATIC decomp/cHero.cpp decomp/cDice.cpp decomp/cGridManager.cpp decomp/BoardRewards.cpp decomp/ScriptHost.cpp decomp/StatusEffects.cpp decomp/TurnOrder.cpp)
target_link_libraries(wargstone_decomp PUBLIC lua502)
target_include_directories(wargstone_decomp PUBLIC decomp)
target_compile_options(wargstone_decomp PRIVATE -Wall -Wextra)

enable_testing()
add_executable(test_hero_gold tests/test_hero_gold.cpp)
target_link_libraries(test_hero_gold PRIVATE wargstone_decomp)
add_test(NAME hero_gold COMMAND test_hero_gold)
add_executable(test_board tests/test_board.cpp)
target_link_libraries(test_board PRIVATE wargstone_decomp)
add_test(NAME board COMMAND test_board)
add_executable(replay_board tests/replay_board.cpp)
target_link_libraries(replay_board PRIVATE wargstone_decomp)
