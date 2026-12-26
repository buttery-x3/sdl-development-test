/**
 * @file
 * @brief Immediate drawing of smooth shapes.
 * @ingroup graphics
 */
#pragma once

#include "StrokeGeometry.hpp"

namespace Graphics
{
    /** @addtogroup graphics
     *  @{
     */

    /// A flat-ended segment with a one-renderer-unit alpha ramp around its edges.
    struct Line
    {
        SDL_FPoint start = {}; ///< Centre of the first end in renderer coordinates.
        SDL_FPoint end = {}; ///< Centre of the last end in renderer coordinates.
        Stroke stroke = {}; ///< Appearance copied into this line.
    };

    /**
     * @brief Build and submit one smooth line on the main thread.
     * @param line Endpoints and stroke settings borrowed for this call.
     * @param target Borrowed renderer, defaulting to the framework renderer.
     * @return False on generation or rendering failure. Check SDL_GetError() for details.
     * @code
     * Graphics::draw(Graphics::Line{
     *     .start = {10, 20}, .end = {80, 40}, .stroke = {.thickness = 2.5f}
     * });
     * @endcode
     */
    inline bool draw(const Line& line, SDL_Renderer* target = renderer())
    {
        // Sequential main-thread draws reuse the buffers, rebuilding the vertices each time.
        static Geometry scratch;
        return buildStroke(scratch, line.start, line.end, line.stroke) && draw(scratch, target);
    }

    /** @} */
}
