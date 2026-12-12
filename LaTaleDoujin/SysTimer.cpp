#include "SysTimer.h"
#include <thread>

SysTimer::SysTimer()
{
    m_timer = CreateWaitableTimerEx(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);;
    tickrate(60);
}

SysTimer::~SysTimer()
{
    CloseHandle(m_timer);
}

float SysTimer::deltaTime()
{
    return m_deltaTime;
}

INT64 SysTimer::queryTime()
{
    LARGE_INTEGER counter;
    LARGE_INTEGER frequency;

    QueryPerformanceCounter(&counter);
    QueryPerformanceFrequency(&frequency);

    return counter.QuadPart * (INT64(1e9) / frequency.QuadPart);
}

void SysTimer::tickrate(int tickrate)
{
    if (tickrate > 0)
        m_interval = INT64(1e9) / tickrate;
    else
        m_interval = 0;

    synchronize();
}

INT64 SysTimer::interval()
{
    return m_interval;
}

void SysTimer::synchronize()
{
    m_lastTime = queryTime();
    m_totalTime = m_lastTime;
}

void SysTimer::tick()
{
    m_totalTime += m_interval;

    while (true)
    {
        INT64 remaining = m_totalTime - queryTime();

        if (remaining <= 2000000) {
            while (queryTime() < m_totalTime)
                std::this_thread::yield();
            break;
        }

        INT64 hus = (remaining - 1000000) / 100;

        LARGE_INTEGER due;
        due.QuadPart = -hus; // Unit of SetWaitableTimer is 100ns. And the value should be negative.

        if (SetWaitableTimerEx(m_timer, &due, 0, NULL, NULL, NULL, 0))
            WaitForSingleObject(m_timer, INFINITE);
    }

    INT64 now = queryTime();
    m_deltaTime = float((now - m_lastTime) / 1e9);
    m_lastTime = now;
}
