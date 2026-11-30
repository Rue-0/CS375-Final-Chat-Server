cmake_minimum_required(VERSION 3.16)
project(CS375_Final_Chat_Server LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Threads REQUIRED)

# Step 0 echo server and client
add_executable(server src/server.cpp)
target_include_directories(server PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(server PRIVATE Threads::Threads)
add_executable(client src/client.cpp)
target_link_libraries(client PRIVATE Threads::Threads)

# Step 1 multi-group chat server (text transport until Step 3 integration)
add_executable(chat_server src/chat_main.cpp src/chat_server.cpp)
target_include_directories(chat_server PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(chat_server PRIVATE Threads::Threads)

# Step 2 binary frame serialization and parsing
add_library(protocol STATIC src/protocol.cpp)
target_include_directories(protocol PUBLIC ${CMAKE_SOURCE_DIR}/include)
add_executable(test_protocol tests/test_protocol.cpp)
target_link_libraries(test_protocol PRIVATE protocol)
enable_testing()
add_test(NAME protocol_tests COMMAND test_protocol)
