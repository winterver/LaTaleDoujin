#pragma once
#include <Windows.h>

class SysTimer
{
public:
    SysTimer();
    ~SysTimer();

    void tickrate(int tickrate);
    void synchronize();
    void tick();

private:
    HANDLE timer;
    INT64 totalTime = 0;
    INT64 lastTime = 0;

public:
    INT64 interval = 0;
    float deltaTime = 0;
};

