#include "sys_timer.h"
#include <thread>

sys_timer::sys_timer()
{
    timer_ = CreateWaitableTimerEx(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);;
    set_framerate(60);
}

sys_timer::~sys_timer()
{
    CloseHandle(timer_);
}

float sys_timer::delta_time()
{
    return delta_time_;
}

INT64 sys_timer::get_time()
{
    LARGE_INTEGER counter;
    LARGE_INTEGER frequency;

    QueryPerformanceCounter(&counter);
    QueryPerformanceFrequency(&frequency);

    return counter.QuadPart * (INT64(1e9) / frequency.QuadPart);
}

void sys_timer::set_framerate(int framerate)
{
    if (framerate > 0)
        interval_ = INT64(1e9) / framerate;
    else
        interval_ = 0;

    sync();
}

INT64 sys_timer::get_interval()
{
    return interval_;
}

void sys_timer::sync()
{
    last_time_ = get_time();
    total_time_ = last_time_;
}

void sys_timer::tick()
{
    total_time_ += interval_;

    while (true)
    {
        INT64 remaining = total_time_ - get_time();

        if (remaining <= 2000000) {
            while (get_time() < total_time_)
                std::this_thread::yield();
            break;
        }

        INT64 hus = (remaining - 1000000) / 100;

        LARGE_INTEGER due;
        due.QuadPart = -hus; // Unit of SetWaitableTimer is 100ns. And the value should be negative.

        if (SetWaitableTimerEx(timer_, &due, 0, NULL, NULL, NULL, 0))
            WaitForSingleObject(timer_, INFINITE);
    }

    INT64 now = get_time();
    delta_time_ = float((now - last_time_) / 1e9);
    last_time_ = now;
}
