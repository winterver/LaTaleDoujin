cmake_minimum_required(VERSION 4.5.1)
project(LaTaleDoujin)

# This CMakeLists.txt targets MSYS2 environment.
# Dependencies:
# mingw-w64-ucrt-x86_64-directxtk
# mingw-w64-ucrt-x86_64-directxmath

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

find_package(DirectXTK)

add_definitions(
    -D_UNICODE
    -DUNICODE
)
add_executable(
    LaTaleDoujin
    main.cpp
    D3D11Application.h
    D3D11Application.cpp
    GameApplication.h
    GameApplication.cpp
    GameScene.h
    GameScene.cpp
    DebugBatch.h
    DebugBatch.cpp
    SysTimer.h
    SysTimer.cpp
    framework.h
)
set_target_properties(
    LaTaleDoujin PROPERTIES
    WIN32_EXECUTABLE "$<NOT:$<CONFIG:Debug>>"
)
target_precompile_headers(
    LaTaleDoujin PRIVATE
    framework.h
)
target_link_options(
    LaTaleDoujin PRIVATE
    -static
)
target_link_libraries(
    LaTaleDoujin PRIVATE
    Microsoft::DirectXTK
    d3d11
    d3dcompiler
)
