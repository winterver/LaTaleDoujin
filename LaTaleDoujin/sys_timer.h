#pragma once
#include <Windows.h>

class sys_timer
{
public:
    sys_timer();
    ~sys_timer();

    float delta_time();
    INT64 get_time();

    void set_framerate(int framerate);
    INT64 get_interval();

    void sync();
    void tick();

private:
    HANDLE timer_;
    INT64 total_time_ = 0;
    INT64 last_time_ = 0;
    INT64 interval_ = 0;
    float delta_time_ = 0;
};

