#include "timer.hpp"

Timer::Timer()
{
    last = clock::now();
}

float Timer::tick()
{
    clock::time_point now = clock::now();
    float dt = std::chrono::duration<float>(now - last).count();
    last = now;
    return dt;
}