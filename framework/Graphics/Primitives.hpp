/**
 * @file
 * @brief Immediate drawing in renderer coordinates, with X right and Y down.
 * @ingroup graphics
 * @note Draw on the main thread. Each call respects the active clip and viewport,
 * blends RGBA over the current target and restores the draw colour and blend mode.
 * Shapes have no world membership, input handling or retained drawing order.
 */
#pragma once

#include "Graphics.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <span>

namespace Graphics
{
    /** @addtogroup graphics
     *  @{
     */

    /// A single SDL point.
    struct Point
    {
        SDL_FPoint position = {}; ///< Renderer position.
        SDL_Color colour = {255, 255, 255, 255}; ///< RGBA, opaque white by default.
    };

    /// A straight segment between two positions.
    struct Line
    {
        SDL_FPoint start = {}; ///< First endpoint.
        SDL_FPoint end = {}; ///< Last endpoint.
        SDL_Color colour = {255, 255, 255, 255}; ///< RGBA stroke.
    };

    /// A straight, flat-ended stroke with a soft edge on all four sides.
    struct SmoothLine
    {
        SDL_FPoint start = {}; ///< Centre of the first end in renderer coordinates.
        SDL_FPoint end = {}; ///< Centre of the last end in renderer coordinates.
        SDL_Color colour = {255, 255, 255, 255}; ///< RGBA before edge coverage.
        float thickness = 1; ///< Full width in renderer units. Fractional widths are allowed.
    };

    /// A connected path. Keep the source array alive until draw() returns.
    struct Polyline
    {
        std::span<const SDL_FPoint> points = {}; ///< Borrowed vertices in drawing order.
        SDL_Color colour = {255, 255, 255, 255}; ///< RGBA stroke.
        bool closed = false; ///< Join the last vertex to the first. Omit the repeated first vertex.
    };

    /// An axis-aligned box.
    struct Rectangle
    {
        SDL_FRect bounds = {}; ///< Top left, width and height in renderer units.
        SDL_Color colour = {255, 255, 255, 255}; ///< RGBA stroke or fill.
        bool filled = false; ///< Fill the interior instead of drawing the perimeter.
    };

    /// A circular outline approximated by 64 straight segments.
    struct Circle
    {
        SDL_FPoint centre = {}; ///< Renderer position of the centre.
        float radius = 0; ///< Nonnegative distance from the centre in renderer units.
        SDL_Color colour = {255, 255, 255, 255}; ///< RGBA stroke.
    };

    namespace Internal
    {
        /**
         * @brief Isolate temporary primitive state even if an SDL drawing operation fails.
         * @tparam Draw Callable returning the SDL operation's success flag.
         * @param target Borrowed renderer.
         * @param colour Straight RGBA colour for this operation.
         * @param drawShape Invoked immediately while the colour and blend mode are active.
         * @return True if drawing and restoration succeeded, or the colour was transparent.
         */
        template<typename Draw>
        inline bool drawPrimitive(SDL_Renderer* target, SDL_Color colour, Draw drawShape)
        {
            if (!colour.a)
                return true;

            SDL_FColor previous;
            SDL_BlendMode mode;
            if (!SDL_GetRenderDrawColorFloat(target, &previous.r, &previous.g, &previous.b, &previous.a) ||
                !SDL_GetRenderDrawBlendMode(target, &mode))
                return false;

            const bool drawn = SDL_SetRenderDrawBlendMode(target, SDL_BLENDMODE_BLEND) &&
                               SDL_SetRenderDrawColor(target, colour.r, colour.g, colour.b, colour.a) &&
                               drawShape();
            const bool colourRestored = SDL_SetRenderDrawColorFloat(target, previous.r, previous.g, previous.b, previous.a);
            const bool modeRestored = SDL_SetRenderDrawBlendMode(target, mode);
            return drawn && colourRestored && modeRestored;
        }
    }

    /**
     * @brief Draw a point.
     * @param point Position and colour.
     * @param target Borrowed renderer, defaulting to the framework renderer.
     * @return True on success. Check SDL_GetError() on failure.
     */
    inline bool draw(const Point& point, SDL_Renderer* target = renderer())
    {
        return Internal::drawPrimitive(target, point.colour, [&] {
            return SDL_RenderPoint(target, point.position.x, point.position.y);
        });
    }

    /**
     * @brief Draw a straight line.
     * @param line Endpoints and stroke colour.
     * @param target Borrowed renderer, defaulting to the framework renderer.
     * @return True on success. Check SDL_GetError() on failure.
     * @code
     * Graphics::draw(Graphics::Line{.start = {10, 20}, .end = {80, 40}});
     * @endcode
     */
    inline bool draw(const Line& line, SDL_Renderer* target = renderer())
    {
        return Internal::drawPrimitive(target, line.colour, [&] {
            return SDL_RenderLine(target, line.start.x, line.start.y, line.end.x, line.end.y);
        });
    }

    /**
     * @brief Approximate anti-aliasing with a one-renderer-unit alpha ramp around a line.
     * @param line Finite endpoints and nonnegative finite width. Zero width or length draws nothing.
     * @param target Borrowed renderer, defaulting to the framework renderer.
     * @return False for invalid dimensions or SDL failure. Check SDL_GetError() for details.
     * @note The ramp scales with the renderer. Widths below one unit reduce peak opacity.
     * @code
     * Graphics::draw(Graphics::SmoothLine{.start = {10, 20}, .end = {80, 40}, .thickness = 2.5f});
     * @endcode
     */
    inline bool draw(const SmoothLine& line, SDL_Renderer* target = renderer())
    {
        const float dx = line.end.x - line.start.x;
        const float dy = line.end.y - line.start.y;
        const float length = std::hypot(dx, dy);
        if (!std::isfinite(length) || !std::isfinite(line.thickness) || line.thickness < 0)
            return SDL_SetError("SmoothLine requires finite length and finite nonnegative thickness");
        if (!length || !line.thickness || !line.colour.a)
            return true;

        const SDL_FPoint along{dx / length, dy / length};
        const SDL_FPoint across{-along.y, along.x};
        const auto colour = line.colour;
        const float alpha = (colour.a / 255.f) * std::min(1.f, line.thickness) * std::min(1.f, length);

        // Measure each corner along and across the line, relative to its start.
        const auto vertex = [&](float distance, float offset, float opacity) -> SDL_Vertex {
            return {{line.start.x + along.x * distance + across.x * offset,
                     line.start.y + along.y * distance + across.y * offset},
                    {colour.r / 255.f, colour.g / 255.f, colour.b / 255.f, opacity}, {}};
        };

        // Centre the fade on the requested edge. At width 1 the inner corners
        // meet on the centreline and the two side ramps form the entire stroke.
        const float inner = std::max(0.f, (line.thickness - 1) * 0.5f);
        const float outer = inner + 1;
        const float inset = std::min(0.5f, length * 0.5f);
        const SDL_Vertex vertices[] = {
            vertex(inset, -inner, alpha), vertex(length - inset, -inner, alpha),
            vertex(length - inset, inner, alpha), vertex(inset, inner, alpha),
            vertex(inset - 1, -outer, 0), vertex(length - inset + 1, -outer, 0),
            vertex(length - inset + 1, outer, 0), vertex(inset - 1, outer, 0)
        };
        // Two triangles per rectangle or trapezoid. Shared edges avoid double blending.
        static constexpr int indices[] = {
            0, 1, 2, 0, 2, 3, // Core
            4, 5, 1, 4, 1, 0, // First side
            5, 6, 2, 5, 2, 1, // End
            6, 7, 3, 6, 3, 2, // Opposite side
            7, 4, 0, 7, 0, 3  // Start
        };
        return Internal::drawPrimitive(target, colour, [&] {
            return SDL_RenderGeometry(target, nullptr, vertices, std::size(vertices), indices, std::size(indices));
        });
    }

    /**
     * @brief Connect successive vertices, optionally closing paths of three or more points.
     * @param path Borrows its points for this call only.
     * @param target Borrowed renderer, defaulting to the framework renderer.
     * @return True on success, including paths shorter than two points. Check SDL_GetError() on failure.
     */
    inline bool draw(const Polyline& path, SDL_Renderer* target = renderer())
    {
        const auto points = path.points;
        if (points.size() < 2)
            return true;
        if (points.size() > std::numeric_limits<int>::max())
            return SDL_SetError("Too many points for SDL_RenderLines");

        return Internal::drawPrimitive(target, path.colour, [&] {
            if (!SDL_RenderLines(target, points.data(), static_cast<int>(points.size())))
                return false;
            if (!path.closed || points.size() == 2)
                return true;
            return SDL_RenderLine(target, points.back().x, points.back().y, points.front().x, points.front().y);
        });
    }

    /**
     * @brief Outline or fill a rectangle.
     * @param rectangle Bounds, colour and fill choice.
     * @param target Borrowed renderer, defaulting to the framework renderer.
     * @return True on success, including empty bounds. Check SDL_GetError() on failure.
     */
    inline bool draw(const Rectangle& rectangle, SDL_Renderer* target = renderer())
    {
        if (rectangle.bounds.w <= 0 || rectangle.bounds.h <= 0)
            return true;
        return Internal::drawPrimitive(target, rectangle.colour, [&] {
            return rectangle.filled ? SDL_RenderFillRect(target, &rectangle.bounds)
                                    : SDL_RenderRect(target, &rectangle.bounds);
        });
    }

    /**
     * @brief Draw a circular outline using a closed polyline.
     * @param circle Centre, finite radius and stroke colour. A zero radius draws nothing.
     * @param target Borrowed renderer, defaulting to the framework renderer.
     * @return False for an invalid radius or drawing failure. Check SDL_GetError() for details.
     */
    inline bool draw(const Circle& circle, SDL_Renderer* target = renderer())
    {
        if (!std::isfinite(circle.radius) || circle.radius < 0)
            return SDL_SetError("Circle radius must be finite and nonnegative");
        if (!circle.radius)
            return true;

        std::array<SDL_FPoint, 64> points;
        const float step = 2 * std::numbers::pi_v<float> / points.size();
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            const float angle = i * step;
            points[i] = {circle.centre.x + circle.radius * std::cos(angle),
                         circle.centre.y + circle.radius * std::sin(angle)};
        }
        return draw(Polyline{.points = points, .colour = circle.colour, .closed = true}, target);
    }

    /** @} */
}
