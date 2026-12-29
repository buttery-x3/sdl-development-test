/**
 * @file
 * @brief Lightweight debug drawing in renderer coordinates, with X right and Y down.
 * @ingroup graphics
 * @note Draw on the main thread. Each call respects the active clip and viewport,
 * blends RGBA over the current target and restores the draw colour and blend mode.
 * Shapes have no world membership, input handling or retained drawing order.
 */
#pragma once

#include "Graphics.hpp"
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <span>

/**
 * @brief Lightweight SDL shapes for diagnostics, available in all builds.
 * @ingroup graphics
 * Pass these shapes to Graphics::draw() to use SDL's native point, line and rectangle calls.
 */
namespace Graphics::Debug
{
    /**
     * @brief A single SDL point.
     * @ingroup graphics
     */
    struct Point
    {
        SDL_FPoint position = {}; ///< Renderer position.
        SDL_Color colour = {255, 255, 255, 255}; ///< RGBA, opaque white by default.
    };

    /**
     * @brief A straight segment between two positions.
     * @ingroup graphics
     */
    struct Line
    {
        SDL_FPoint start = {}; ///< First endpoint.
        SDL_FPoint end = {}; ///< Last endpoint.
        SDL_Color colour = {255, 255, 255, 255}; ///< RGBA stroke.
    };

    /**
     * @brief A connected path. Keep the source array alive until draw() returns.
     * @ingroup graphics
     */
    struct Polyline
    {
        std::span<const SDL_FPoint> points = {}; ///< Borrowed vertices in drawing order.
        SDL_Color colour = {255, 255, 255, 255}; ///< RGBA stroke.
        bool closed = false; ///< Join the last vertex to the first. Omit the repeated first vertex.
    };

    /**
     * @brief An axis-aligned box.
     * @ingroup graphics
     */
    struct Rectangle
    {
        SDL_FRect bounds = {}; ///< Top left, width and height in renderer units.
        SDL_Color colour = {255, 255, 255, 255}; ///< RGBA stroke or fill.
        bool filled = false; ///< Fill the interior instead of drawing the perimeter.
    };

    /**
     * @brief A circular outline approximated by 64 straight segments.
     * @ingroup graphics
     */
    struct Circle
    {
        SDL_FPoint centre = {}; ///< Renderer position of the centre.
        float radius = 0; ///< Nonnegative distance from the centre in renderer units.
        SDL_Color colour = {255, 255, 255, 255}; ///< RGBA stroke.
    };
}

// These draw overloads borrow the current SDL state and restore it after each diagnostic shape.
namespace Graphics
{
    // Save and restore state even when an SDL primitive fails to draw.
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

    /** @addtogroup graphics
     *  @{
     */

    /**
     * @brief Draw a point.
     * @param point Position and colour.
     * @param target Borrowed renderer, defaulting to the framework renderer.
     * @return True on success. Check SDL_GetError() on failure.
     */
    inline bool draw(const Debug::Point& point, SDL_Renderer* target = renderer())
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
     * Graphics::draw(Graphics::Debug::Line{.start = {10, 20}, .end = {80, 40}});
     * @endcode
     */
    inline bool draw(const Debug::Line& line, SDL_Renderer* target = renderer())
    {
        return Internal::drawPrimitive(target, line.colour, [&] {
            return SDL_RenderLine(target, line.start.x, line.start.y, line.end.x, line.end.y);
        });
    }

    /**
     * @brief Connect successive vertices, optionally closing paths of three or more points.
     * @param path Borrows its points for this call only.
     * @param target Borrowed renderer, defaulting to the framework renderer.
     * @return True on success, including paths shorter than two points. Check SDL_GetError() on failure.
     */
    inline bool draw(const Debug::Polyline& path, SDL_Renderer* target = renderer())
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
    inline bool draw(const Debug::Rectangle& rectangle, SDL_Renderer* target = renderer())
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
    inline bool draw(const Debug::Circle& circle, SDL_Renderer* target = renderer())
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
        return draw(Debug::Polyline{.points = points, .colour = circle.colour, .closed = true}, target);
    }

    /** @} */
}
