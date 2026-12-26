/**
 * @file
 * @brief Spatial values shared by world objects and immediate drawing.
 * @ingroup core
 */
#pragma once

#include <SDL3/SDL_rect.h>

namespace Framework
{
    /**
     * @brief Position, scale and rotation in the coordinate space chosen by the caller.
     * @ingroup core
     * Positive X points right and positive Y points down. A world object stores world
     * units. Direct sprite drawing expects renderer coordinates and applies no camera.
     */
    struct Transform2D
    {
        SDL_FPoint position = {}; ///< Location of the local origin.
        SDL_FPoint scale = {1, 1}; ///< Independent horizontal and vertical multipliers.
        double rotation = 0; ///< Clockwise degrees around the local origin.
    };
}
