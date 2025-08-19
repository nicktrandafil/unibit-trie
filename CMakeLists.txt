cmake_minimum_required(VERSION 3.16)

project(unibit-trie LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(unibit-trie main.cpp unibit_trie.h)

find_package(Catch2 REQUIRED)
add_executable(test_unibit_trie test_unibit_trie.cpp)
target_link_libraries(test_unibit_trie Catch2::Catch2WithMain)

include(GNUInstallDirs)
install(TARGETS unibit-trie
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
