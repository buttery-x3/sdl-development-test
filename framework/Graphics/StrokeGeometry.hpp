/**
 * @file
 * @brief Build stroke triangles independently of SDL rendering.
 * @ingroup graphics
 */
#pragma once

#include "Geometry.hpp"
#include "Stroke.hpp"
#include "../Math/Vector2.hpp"
#include <algorithm>
#include <cmath>

namespace Graphics
{
    /** @addtogroup graphics
     *  @{
     */

    /**
     * @brief Replace a mesh with a flat-ended segment and its anti-aliasing fringe.
     * @param geometry Caller-owned output. Previous contents are cleared even on failure.
     * @param start First endpoint in renderer coordinates.
     * @param end Last endpoint in renderer coordinates.
     * @param stroke Colour and finite nonnegative width. Widths below one unit reduce peak opacity.
     * @return False for invalid dimensions. Zero length, zero width or transparent colour produces an empty mesh.
     * @note No renderer is required. Draw the resulting geometry repeatedly until the shape or style changes.
     * @code
     * Graphics::Geometry mesh;
     * if (Graphics::buildStroke(mesh, {10, 20}, {80, 40}, {.thickness = 3}))
     *     Graphics::draw(mesh);
     * @endcode
     */
    inline bool buildStroke(Geometry& geometry, SDL_FPoint start, SDL_FPoint end, const Stroke& stroke)
    {
        geometry.clear();
        using namespace Math;
        const auto delta = end - start;
        const float length = Math::length(delta);
        if (!std::isfinite(length) || !std::isfinite(stroke.thickness) || stroke.thickness < 0)
            return SDL_SetError("Stroke requires finite length and finite nonnegative thickness");
        if (!length || !stroke.thickness || !stroke.colour.a)
            return true;

        // Reuse the length already needed for the end caps.
        const auto along = delta / length;
        const auto across = Math::perpendicular(along);
        const auto colour = stroke.colour;
        const float alpha = (colour.a / 255.f) * std::min(1.f, stroke.thickness) * std::min(1.f, length);

        // Measure each corner along and across the line, relative to its start.
        const auto vertex = [&](float distance, float offset, float opacity) -> SDL_Vertex {
            return {start + along * distance + across * offset,
                    {colour.r / 255.f, colour.g / 255.f, colour.b / 255.f, opacity}, {}};
        };

        // Centre the fade on the requested edge. At width 1 the inner corners
        // meet on the centreline and the two side ramps form the entire stroke.
        const float inner = std::max(0.f, (stroke.thickness - 1) * 0.5f);
        const float outer = inner + 1;
        const float inset = std::min(0.5f, length * 0.5f);
        geometry.vertices = {
            vertex(inset, -inner, alpha), vertex(length - inset, -inner, alpha),
            vertex(length - inset, inner, alpha), vertex(inset, inner, alpha),
            vertex(inset - 1, -outer, 0), vertex(length - inset + 1, -outer, 0),
            vertex(length - inset + 1, outer, 0), vertex(inset - 1, outer, 0)
        };
        // Two triangles per rectangle or trapezoid. Shared edges avoid double blending.
        geometry.indices = {
            0, 1, 2, 0, 2, 3, // Core
            4, 5, 1, 4, 1, 0, // First side
            5, 6, 2, 5, 2, 1, // End
            6, 7, 3, 6, 3, 2, // Opposite side
            7, 4, 0, 7, 0, 3  // Start
        };
        return true;
    }

    /** @} */
}
