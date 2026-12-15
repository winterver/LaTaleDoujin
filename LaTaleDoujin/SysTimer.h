#pragma once
#include <Windows.h>

class SysTimer
{
public:
    SysTimer();
    ~SysTimer();

    void Tickrate(int tickrate);
    void Synchronize();
    void Tick();

private:
    HANDLE Timer;
    INT64 TotalTime = 0;
    INT64 LastTime = 0;
    INT64 _Interval = 0;
    float _DeltaTime = 0;

public:
    const INT64& Interval = _Interval;
    const float& DeltaTime = _DeltaTime;
};

