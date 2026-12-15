#include "SysTimer.h"
#include <thread>

static INT64 queryTime()
{
    LARGE_INTEGER counter;
    LARGE_INTEGER frequency;

    QueryPerformanceCounter(&counter);
    QueryPerformanceFrequency(&frequency);

    return counter.QuadPart * (INT64(1e9) / frequency.QuadPart);
}

SysTimer::SysTimer()
{
    Timer = CreateWaitableTimerEx(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);;
    Tickrate(60);
}

SysTimer::~SysTimer()
{
    CloseHandle(Timer);
}

void SysTimer::Tickrate(int tickrate)
{
    if (tickrate > 0)
        Interval_ = INT64(1e9) / tickrate;
    else
        Interval_ = 0;

    Synchronize();
}

void SysTimer::Synchronize()
{
    LastTime = queryTime();
    TotalTime = LastTime;
}

void SysTimer::Tick()
{
    TotalTime += Interval_;

    while (true)
    {
        INT64 remaining = TotalTime - queryTime();

        if (remaining <= 2000000) {
            while (queryTime() < TotalTime)
                std::this_thread::yield();
            break;
        }

        INT64 hus = (remaining - 1000000) / 100;

        LARGE_INTEGER due;
        due.QuadPart = -hus; // Unit of SetWaitableTimer is 100ns. And the value should be negative.

        if (SetWaitableTimerEx(Timer, &due, 0, NULL, NULL, NULL, 0))
            WaitForSingleObject(Timer, INFINITE);
    }

    INT64 now = queryTime();
    DeltaTime_ = float((now - LastTime) / 1e9);
    LastTime = now;
}
