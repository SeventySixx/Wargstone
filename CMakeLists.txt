cmake_minimum_required(VERSION 3.20)
project(Wargstone LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(wargstone_decomp STATIC decomp/cHero.cpp decomp/cDice.cpp decomp/cGridManager.cpp decomp/BoardRewards.cpp)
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
