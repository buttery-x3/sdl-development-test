#pragma once

#include <SDL3/SDL.h>

// Starts on construction. Pass a shared SDL timestamp to sample timers together.
class Timer
{
public:
    double elapsed(Uint64 now = SDL_GetTicksNS()) const
    {
        return (now - start) / nanosecondsPerSecond;
    }

    void reset(Uint64 now = SDL_GetTicksNS())
    {
        start = now;
    }

    double restart(Uint64 now = SDL_GetTicksNS())
    {
        const double seconds = elapsed(now);
        reset(now);
        return seconds;
    }

private:
    static constexpr double nanosecondsPerSecond = 1'000'000'000.0;
    Uint64 start = SDL_GetTicksNS();
};
