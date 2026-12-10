#include "timer.hpp"

Timer::Timer()
{
    last = clock::now();
}

double Timer::tick()
{
    clock::time_point now = clock::now();
    double dt = std::chrono::duration<double>(now - last).count();
    last = now;
    return dt;
}