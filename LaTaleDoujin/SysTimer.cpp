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
    timer = CreateWaitableTimerEx(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);;
    tickrate(60);
}

SysTimer::~SysTimer()
{
    CloseHandle(timer);
}

void SysTimer::tickrate(int tickrate)
{
    if (tickrate > 0)
        interval = INT64(1e9) / tickrate;
    else
        interval = 0;

    synchronize();
}

void SysTimer::synchronize()
{
    lastTime = queryTime();
    totalTime = lastTime;
}

void SysTimer::tick()
{
    totalTime += interval;

    while (true)
    {
        INT64 remaining = totalTime - queryTime();

        if (remaining <= 2000000) {
            while (queryTime() < totalTime)
                std::this_thread::yield();
            break;
        }

        INT64 hus = (remaining - 1000000) / 100;

        LARGE_INTEGER due;
        due.QuadPart = -hus; // Unit of SetWaitableTimer is 100ns. And the value should be negative.

        if (SetWaitableTimerEx(timer, &due, 0, NULL, NULL, NULL, 0))
            WaitForSingleObject(timer, INFINITE);
    }

    INT64 now = queryTime();
    deltaTime = float((now - lastTime) / 1e9);
    lastTime = now;
}
