#pragma once
#include "framework.h"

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
    INT64 Interval_ = 0;
    float DeltaTime_ = 0;

public:
    const INT64& Interval = Interval_;
    const float& DeltaTime = DeltaTime_;
};
