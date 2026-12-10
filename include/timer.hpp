#ifndef TIMER_HPP
#define TIMER_HPP

#include <chrono>

class Timer
{
private:
    using clock = std::chrono::steady_clock;
    clock::time_point last;
public:
    Timer();
    double tick();
};

#endif