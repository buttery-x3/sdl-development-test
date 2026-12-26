/**
 * @file
 * @brief Appearance shared by smooth strokes.
 * @ingroup graphics
 */
#pragma once

#include <SDL3/SDL_pixels.h>

namespace Graphics
{
    /** @addtogroup graphics
     *  @{
     */

    /// Value settings copied into a shape and baked into its generated vertices.
    struct Stroke
    {
        SDL_Color colour = {255, 255, 255, 255}; ///< Straight RGBA before edge coverage.
        float thickness = 1; ///< Full width in renderer units. Fractional widths are allowed.
    };

    /** @} */
}
