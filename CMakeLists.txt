cmake_minimum_required(VERSION 4.5.1)
project(LaTaleDoujin)

# This CMakeLists.txt targets MSYS2 UCRT64/CLANG64 environment.
# Dependencies:
# mingw-w64-{ucrt/clang}-x86_64-directxtk
# mingw-w64-{ucrt/clang}-x86_64-directxmath

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

add_subdirectory(Lua-5.5.1)
add_subdirectory(LaTaleDoujin)
