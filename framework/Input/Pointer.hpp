/**
 * @file
 * @brief Mouse input independent of UI routing.
 * @ingroup input
 */
#pragma once

#include <SDL3/SDL_rect.h>

namespace Input
{
    /** @addtogroup input
     *  @{
     */

    /// Physical pointer actions. Hover and capture changes belong to the canvas.
    enum class PointerAction { Down, Up, Move, Scroll };

    /// One pointer sample in host window coordinates, currently matching renderer units.
    struct Pointer
    {
        PointerAction action; ///< Reason for the sample.
        SDL_FPoint position; ///< Absolute position, including any canvas origin.
        Uint8 button = 0; ///< SDL button number for Down and Up.
        Uint8 clicks = 0; ///< Consecutive click count for button events.
        SDL_FPoint scroll = {}; ///< Wheel units, positive right and up after direction correction.
    };

    /** @} */
}
