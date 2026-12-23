#pragma once

#include "Timer.hpp"

namespace EngineTime
{
    namespace Internal
    {
        inline Timer applicationTimer;
        inline Timer frameTimer;
        inline Timer fpsTimer;

        inline double frameSeconds = 0.0;
        inline double runtimeSeconds = 0.0;
        inline double frameRate = 0.0;
        inline int frameCount = 0;
        inline bool fpsUpdated = false;
    }

    inline void init()
    {
        const Uint64 now = SDL_GetTicksNS();
        Internal::applicationTimer.reset(now);
        Internal::frameTimer.reset(now);
        Internal::fpsTimer.reset(now);
        Internal::frameSeconds = 0.0;
        Internal::runtimeSeconds = 0.0;
        Internal::frameRate = 0.0;
        Internal::frameCount = 0;
        Internal::fpsUpdated = false;
    }

    // Call once per frame. Returns true when a new FPS sample is ready.
    inline bool update()
    {
        const Uint64 now = SDL_GetTicksNS();
        Internal::frameSeconds = Internal::frameTimer.restart(now);
        Internal::runtimeSeconds = Internal::applicationTimer.elapsed(now);

        ++Internal::frameCount;
        const double sampleSeconds = Internal::fpsTimer.elapsed(now);
        Internal::fpsUpdated = sampleSeconds >= 1.0;
        if (!Internal::fpsUpdated)
            return false;

        Internal::frameRate = Internal::frameCount / sampleSeconds;
        Internal::fpsTimer.reset(now);
        Internal::frameCount = 0;
        return true;
    }

    inline double deltaTime()
    {
        return Internal::frameSeconds;
    }

    inline double runtime()
    {
        return Internal::runtimeSeconds;
    }

    inline double fps()
    {
        return Internal::frameRate;
    }

    inline bool fpsUpdated()
    {
        return Internal::fpsUpdated;
    }
}
