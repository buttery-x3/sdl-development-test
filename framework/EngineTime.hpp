/**
 * @file
 * @brief Shared frame clock and performance samples.
 * @ingroup timing
 */
#pragma once

#include "Timer.hpp"

/** @defgroup timing Timing
 *  @brief Independent stopwatches and application-wide frame measurements.
 */

/**
 * @brief Frame statistics sampled once per application update.
 * @ingroup timing
 */
namespace EngineTime
{
    /** @brief Shared counters and stopwatches maintained by init() and update().
     *  @ingroup timing
     */
    namespace Internal
    {
        inline Timer applicationTimer; ///< Runs continuously from initialisation.
        inline Timer frameTimer;       ///< Restarts at each frame boundary.
        inline Timer fpsTimer;         ///< Measures the current sampling interval.

        inline double frameSeconds = 0.0;   ///< Duration of the last frame in seconds.
        inline double runtimeSeconds = 0.0; ///< Runtime captured at the start of this frame.
        inline double frameRate = 0.0;      ///< Last completed sample in frames per second.
        inline int frameCount = 0;          ///< Frames accumulated in the current interval.
        inline bool fpsUpdated = false;     ///< True for the frame that closed the sample.
    }

    /** @addtogroup timing
     *  @{
     */

    /**
     * @brief Reset all measurements after application startup.
     * @note The first frame measures time from this call.
     */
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

    /**
     * @brief Sample all clocks once at the beginning of a frame.
     * @return True when a new FPS sample covering at least one second is available.
     */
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

        // A sample can exceed one second. Divide by its actual duration.
        Internal::frameRate = Internal::frameCount / sampleSeconds;
        Internal::fpsTimer.reset(now);
        Internal::frameCount = 0;
        return true;
    }

    /**
     * @brief Read the frame interval.
     * @return Seconds since the previous update or initialisation.
     */
    inline double deltaTime()
    {
        return Internal::frameSeconds;
    }

    /**
     * @brief Read elapsed runtime at the latest frame boundary.
     * @return Seconds since EngineTime::init(), excluding application startup.
     */
    inline double runtime()
    {
        return Internal::runtimeSeconds;
    }

    /**
     * @brief Read the last completed frame-rate sample.
     * @return Average frames per second, or zero until the first sample completes.
     */
    inline double fps()
    {
        return Internal::frameRate;
    }

    /**
     * @brief Check whether the current frame completed a sample.
     * @return True if the most recent update() refreshed fps().
     */
    inline bool fpsUpdated()
    {
        return Internal::fpsUpdated;
    }
    /** @} */
}
