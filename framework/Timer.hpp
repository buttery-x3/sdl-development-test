/**
 * @file
 * @brief Independent elapsed-time measurements.
 * @ingroup timing
 */
#pragma once

#include <SDL3/SDL.h>

/**
 * @brief A stopwatch that starts on construction and reports seconds.
 * @ingroup timing
 *
 * Pass the same SDL_GetTicksNS() reading to several timers to sample them
 * at one instant. Explicit timestamps must be at least as recent as the start.
 *
 * @code
 * Timer timer;
 * const double firstInterval = timer.restart();
 * @endcode
 */
class Timer
{
public:
    /**
     * @brief Read the interval without moving the start time.
     * @param now SDL timestamp in nanoseconds, sampled on demand by default.
     * @return Seconds since construction or the last reset or restart.
     */
    double elapsed(Uint64 now = SDL_GetTicksNS()) const
    {
        return (now - start) / nanosecondsPerSecond;
    }

    /**
     * @brief Start a new interval and discard the previous one.
     * @param now New start in SDL nanoseconds. Defaults to the current timestamp.
     */
    void reset(Uint64 now = SDL_GetTicksNS())
    {
        start = now;
    }

    /**
     * @brief Finish the current interval and start the next at the same instant.
     * @param now Shared interval boundary in SDL nanoseconds. Defaults to the current timestamp.
     * @return Duration of the completed interval in seconds.
     */
    double restart(Uint64 now = SDL_GetTicksNS())
    {
        const double seconds = elapsed(now);
        reset(now);
        return seconds;
    }

private:
    /// Floating-point divisor preserves fractional seconds in elapsed().
    static constexpr double nanosecondsPerSecond = 1'000'000'000.0;
    /// SDL timestamp in nanoseconds at construction or the last interval boundary.
    Uint64 start = SDL_GetTicksNS();
};
