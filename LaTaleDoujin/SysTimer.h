#pragma once
#include <Windows.h>

class SysTimer
{
public:
    SysTimer();
    ~SysTimer();

    float deltaTime();
    INT64 getTime();

    void setFramerate(int framerate);
    INT64 getInterval();

    void sync();
    void tick();

private:
    HANDLE m_timer;
    INT64 m_totalTime = 0;
    INT64 m_lastTime = 0;
    INT64 m_interval = 0;
    float m_deltaTime = 0;
};

