# Desktop-only build for the Uprising networking layer. No raylib, no Android.
# From the repo root:
#   cmake -S app/src/main/cpp/game/uprising -B build/uprising && cmake --build build/uprising
#   ./build/uprising/net_tests 1      (run exercise 1's tests; no number runs them all)
cmake_minimum_required(VERSION 3.22.1)
project(UprisingNet CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(UPRISING_SANITIZE "Catch memory bugs and undefined behaviour" ON)

add_library(uprising_net STATIC
    net/Bytes.cpp
    net/UdpSocket.cpp
    net/Packet.cpp
    net/Acks.cpp
    net/Reliable.cpp
    net/Players.cpp
    net/Connection.cpp
)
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

enable_testing()
add_test(NAME connection COMMAND connection_tests)
foreach(n RANGE 1 5)
    add_test(NAME exercise_${n} COMMAND net_tests ${n})
endforeach()
