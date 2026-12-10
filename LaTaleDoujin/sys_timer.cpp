#include "sys_timer.h"
#include <thread>

SysTimer::SysTimer()
{
    timer_ = CreateWaitableTimerEx(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);;
    setFramerate(60);
}

SysTimer::~SysTimer()
{
    CloseHandle(timer_);
}

float SysTimer::deltaTime()
{
    return deltaTime_;
}

INT64 SysTimer::getTime()
{
    LARGE_INTEGER counter;
    LARGE_INTEGER frequency;

    QueryPerformanceCounter(&counter);
    QueryPerformanceFrequency(&frequency);

    return counter.QuadPart * (INT64(1e9) / frequency.QuadPart);
}

void SysTimer::setFramerate(int framerate)
{
    if (framerate > 0)
        interval_ = INT64(1e9) / framerate;
    else
        interval_ = 0;

    sync();
}

INT64 SysTimer::getInterval()
{
    return interval_;
}

void SysTimer::sync()
{
    lastTime_ = getTime();
    totalTime_ = lastTime_;
}

void SysTimer::tick()
{
    totalTime_ += interval_;

    while (true)
    {
        INT64 remaining = totalTime_ - getTime();

        if (remaining <= 2000000) {
            while (getTime() < totalTime_)
                std::this_thread::yield();
            break;
        }

        INT64 hus = (remaining - 1000000) / 100;

        LARGE_INTEGER due;
        due.QuadPart = -hus; // Unit of SetWaitableTimer is 100ns. And the value should be negative.

        if (SetWaitableTimerEx(timer_, &due, 0, NULL, NULL, NULL, 0))
            WaitForSingleObject(timer_, INFINITE);
    }

    INT64 now = getTime();
    deltaTime_ = float((now - lastTime_) / 1e9);
    lastTime_ = now;
}
