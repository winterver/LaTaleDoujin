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
    HANDLE timer_;
    INT64 totalTime_ = 0;
    INT64 lastTime_ = 0;
    INT64 interval_ = 0;
    float deltaTime_ = 0;
};

