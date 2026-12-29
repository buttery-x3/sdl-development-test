/**
 * @file
 * @brief Immediate drawing of smooth shapes.
 * @ingroup graphics
 */
#pragma once

#include "StrokeGeometry.hpp"
#include <array>

// Use these shapes for immediate drawing. Keep Geometry instead to reuse a generated stroke.
namespace Graphics
{
    /**
     * @brief An anti-aliased segment with the same stroke cap at both endpoints.
     * @ingroup graphics
     */
    struct Line
    {
        SDL_FPoint start = {}; ///< Centre of the first end in renderer coordinates.
        SDL_FPoint end = {}; ///< Centre of the last end in renderer coordinates.
        Stroke stroke = {}; ///< Appearance copied into this line.
    };

    /**
     * @brief A connected stroke with joins at the corners and caps on open paths.
     * @ingroup graphics
     */
    struct Polyline
    {
        std::span<const SDL_FPoint> points = {}; ///< Renderer positions borrowed until draw() returns.
        Stroke stroke = {}; ///< Appearance shared by all segments and joins.
        bool closed = false; ///< Join the last vertex to the first without repeating it in points.
    };

    /** @addtogroup graphics
     *  @{
     */

    /**
     * @brief Build and submit a connected stroke on the main thread.
     * @param path Borrowed points, style and closure. Consecutive duplicate points are ignored.
     * @param target Borrowed renderer, defaulting to the framework renderer.
     * @return False on generation or rendering failure. Check SDL_GetError() for details.
     * @code
     * const SDL_FPoint points[] = {{20, 60}, {50, 10}, {80, 60}};
     * Graphics::draw(Graphics::Polyline{.points = points, .stroke = {.thickness = 5}, .closed = true});
     * @endcode
     */
    inline bool draw(const Polyline& path, SDL_Renderer* target = renderer())
    {
        // Sequential main-thread draws reuse the buffers, rebuilding the vertices each time.
        static Geometry scratch;
        return buildStroke(scratch, path.points, path.stroke, path.closed) && draw(scratch, target);
    }

    /**
     * @brief Build and submit one smooth line on the main thread.
     * @param line Endpoints and stroke settings borrowed for this call.
     * @param target Borrowed renderer, defaulting to the framework renderer.
     * @return False on generation or rendering failure. Check SDL_GetError() for details.
     * @code
     * Graphics::draw(Graphics::Line{
     *     .start = {10, 20}, .end = {80, 40}, .stroke = {.thickness = 2.5f, .cap = Graphics::LineCap::Round}
     * });
     * @endcode
     */
    inline bool draw(const Line& line, SDL_Renderer* target = renderer())
    {
        const std::array points{line.start, line.end};
        return draw(Polyline{.points = points, .stroke = line.stroke}, target);
    }

    /** @} */
}
