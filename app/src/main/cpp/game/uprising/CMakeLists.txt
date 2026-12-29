# Desktop build of Uprising: the game in a window, and the tests.
# From the repo root:
#   cmake -S app/src/main/cpp/game/uprising -B build/uprising && cmake --build build/uprising
#   ./build/uprising/net_tests 1      (run exercise 1's tests; no number runs them all)
cmake_minimum_required(VERSION 3.22.1)
project(UprisingNet CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(UPRISING_SANITIZE "Catch memory bugs and undefined behaviour" ON)

include(sources.cmake)
add_library(uprising_net STATIC ${UPRISING_NET_SOURCES})
target_include_directories(uprising_net PUBLIC .)
target_compile_options(uprising_net PUBLIC -Wall -Wextra)
if(UPRISING_SANITIZE)
    target_compile_options(uprising_net PUBLIC -g -fsanitize=address,undefined)
    target_link_options(uprising_net PUBLIC -fsanitize=address,undefined)
endif()

add_executable(net_tests tests/NetTests.cpp)
target_link_libraries(net_tests PRIVATE uprising_net)

add_executable(net_demo tools/NetDemo.cpp)
target_link_libraries(net_demo PRIVATE uprising_net)

add_executable(connection_tests tests/ConnectionTests.cpp)
target_link_libraries(connection_tests PRIVATE uprising_net)

add_executable(chat_demo tools/ChatDemo.cpp)
target_link_libraries(chat_demo PRIVATE uprising_net)

add_library(uprising_game STATIC ${UPRISING_GAME_SOURCES})
target_link_libraries(uprising_game PUBLIC uprising_net)

add_executable(game_tests tests/GameTests.cpp)
target_link_libraries(game_tests PRIVATE uprising_game)

# The game in a window
set(PLATFORM "Desktop" CACHE STRING "")
set(BUILD_EXAMPLES OFF CACHE BOOL "")
set(BUILD_SHARED_LIBS OFF CACHE BOOL "")
enable_language(C)
add_subdirectory(../../external/raylib raylib EXCLUDE_FROM_ALL)
add_library(uprising_view STATIC ${UPRISING_VIEW_SOURCES})
target_link_libraries(uprising_view PUBLIC uprising_game raylib)
add_executable(uprising tools/Desktop.cpp)
target_link_libraries(uprising PRIVATE uprising_view)
get_filename_component(UPRISING_ASSETS ../../../assets/ ABSOLUTE)
target_compile_definitions(uprising PRIVATE UPRISING_ASSETS="${UPRISING_ASSETS}/")

enable_testing()
add_test(NAME game COMMAND game_tests)
add_test(NAME connection COMMAND connection_tests)
foreach(n RANGE 1 5)
    add_test(NAME exercise_${n} COMMAND net_tests ${n})
endforeach()
