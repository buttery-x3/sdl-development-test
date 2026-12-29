/**
 * @file
 * @brief Appearance shared by smooth strokes.
 * @ingroup graphics
 */
#pragma once

#include <SDL3/SDL_pixels.h>

// Open ends use caps. Connections between segments use joins, including the seam of a closed path.
namespace Graphics
{
    /**
     * @brief Treatment of both endpoints of an open stroke.
     * @ingroup graphics
     */
    enum class LineCap
    {
        Butt,   ///< Stop at the endpoint.
        Square, ///< Extend the flat end by half the stroke width.
        Round   ///< Centre a semicircle on the endpoint.
    };

    /**
     * @brief Treatment of the outside of a connected stroke corner.
     * @ingroup graphics
     */
    enum class LineJoin
    {
        Miter, ///< Intersect the edges. Bevel if the tip exceeds the limit or adjacent segments are too short.
        Bevel, ///< Cut directly between the outside edges.
        Round  ///< Follow a circular arc centred on the corner.
    };

    /**
     * @brief Value settings copied into a shape and baked into its generated vertices.
     * @ingroup graphics
     */
    struct Stroke
    {
        SDL_Color colour = {255, 255, 255, 255}; ///< Straight RGBA before edge coverage.
        float thickness = 1; ///< Full width in renderer units. Fractional widths are allowed.
        LineCap cap = LineCap::Butt; ///< Both ends of an open path. Closed loops have no caps.
        LineJoin join = LineJoin::Miter; ///< Corner treatment for connected segments.
        float miterLimit = 4; ///< Maximum tip distance in half-widths. Must be finite and at least one.
    };
}
