cmake_minimum_required(VERSION 4.5.1)
project(LaTaleDoujin)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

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
    Registry.h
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
    lua
)

add_executable(benchmark benchmark.cpp Registry.h)
