/**
 * @file
 * @brief Optional sandbox drawing samples.
 * @ingroup app_demos
 */
#pragma once

#include "../../framework/EngineTime.hpp"
#include "../../framework/Graphics/DebugPrimitives.hpp"
#include "../../framework/Graphics/Shapes.hpp"
#include "../../framework/UI/Layout.hpp"
#include <array>
#include <cmath>

// Optional sandbox drawing samples.
namespace Editor
{
    /**
     * @brief Draw the original primitive, rotating line and stroke comparisons on demand.
     * @ingroup app_demos
     * @code
     * Editor::GraphicsDemo{canvas->size()}.draw();
     * @endcode
     */
    struct GraphicsDemo
    {
        UI::Size extent; ///< Current canvas dimensions used to centre the samples.

        /// @return True if all three samples drew successfully on the framework renderer.
        bool draw() const
        {
            return drawPrimitiveDemo() && drawLineComparison() && drawJoinComparison();
        }

    private:
        /// @return Whether the sample shapes above the sparks drew successfully.
        bool drawPrimitiveDemo() const
        {
            const float x = std::floor(extent.width * 0.5f);
            const float y = std::floor(extent.height * 0.5f) - 130;
            constexpr SDL_Color orange{255, 149, 48, 255};
            constexpr SDL_Color blue{64, 207, 255, 255};
            const SDL_FRect square{x - 78, y - 18, 36, 36};
            const std::array<SDL_FPoint, 3> triangle{{
                {x, y - 18}, {x + 20, y + 17}, {x - 20, y + 17}
            }};

            return Graphics::draw(Graphics::Debug::Rectangle{.bounds = square, .colour = {255, 149, 48, 80}, .filled = true}) &&
                   Graphics::draw(Graphics::Debug::Rectangle{.bounds = square, .colour = orange}) &&
                   Graphics::draw(Graphics::Debug::Polyline{.points = triangle, .closed = true}) &&
                   Graphics::draw(Graphics::Debug::Circle{.centre = {x + 60, y}, .radius = 18, .colour = blue}) &&
                   Graphics::draw(Graphics::Debug::Point{.position = {x + 60, y}}) &&
                   Graphics::draw(Graphics::Debug::Line{.start = {x - 78, y + 34}, .end = {x + 78, y + 34},
                                                        .colour = {255, 255, 255, 100}});
        }

        /// @return Whether the native, smooth and variable-width samples below the sparks drew successfully.
        bool drawLineComparison() const
        {
            const float x = std::floor(extent.width * 0.5f) + 0.5f;
            const float y = std::floor(extent.height * 0.5f) + 174.5f;
            const double seconds = EngineTime::runtime();
            const double angle = seconds * 0.5;
            const float dx = 64 * std::cos(angle);
            const float dy = 64 * std::sin(angle);
            const float width = 5.5 + 4.5 * std::sin(seconds * 1.5);

            // Use the same direction, length and colour to isolate the effect of edge smoothing.
            return Graphics::draw(Graphics::Debug::Line{
                       .start = {x - 160 - dx, y - dy}, .end = {x - 160 + dx, y + dy}}) &&
                   Graphics::draw(Graphics::Line{
                       .start = {x - dx, y - dy}, .end = {x + dx, y + dy}}) &&
                   Graphics::draw(Graphics::Line{
                       .start = {x + 160 - dx, y - dy}, .end = {x + 160 + dx, y + dy},
                       .stroke = {.thickness = width}});
        }

        /// @return Whether the three join and cap comparisons and closed outline drew successfully.
        bool drawJoinComparison() const
        {
            const float x = std::floor(extent.width * 0.5f);
            const float y = std::floor(extent.height * 0.5f);
            const float left = x - 232;
            const float right = x + 232;
            // Vertical guides mark the requested endpoints before the caps extend the stroke.
            for (float guide : {right - 72, right + 72})
            {
                if (!Graphics::draw(Graphics::Line{
                        .start = {guide, y - 96}, .end = {guide, y + 96},
                        .stroke = {.colour = {156, 180, 218, 150}}}))
                    return false;
            }

            const auto row = [left, right](float cy, Graphics::Stroke stroke) {
                const SDL_FPoint points[] = {
                    {left - 84, cy + 14}, {left - 42, cy - 14}, {left, cy + 14},
                    {left + 42, cy - 14}, {left + 84, cy + 14}
                };
                return Graphics::draw(Graphics::Polyline{.points = points, .stroke = stroke}) &&
                       Graphics::draw(Graphics::Line{
                           .start = {right - 72, cy}, .end = {right + 72, cy}, .stroke = stroke});
            };
            const SDL_FPoint diamond[] = {{x, y - 68}, {x + 88, y}, {x, y + 68}, {x - 88, y}};
            return row(y - 72, {.colour = {64, 207, 255, 255}, .thickness = 20,
                                .cap = Graphics::LineCap::Butt, .join = Graphics::LineJoin::Miter}) &&
                   row(y, {.colour = {255, 149, 48, 255}, .thickness = 20,
                           .cap = Graphics::LineCap::Square, .join = Graphics::LineJoin::Bevel}) &&
                   row(y + 72, {.colour = {94, 230, 181, 255}, .thickness = 20,
                                .cap = Graphics::LineCap::Round, .join = Graphics::LineJoin::Round}) &&
                   Graphics::draw(Graphics::Polyline{
                       .points = diamond, .stroke = {.colour = {156, 180, 218, 145}, .thickness = 2},
                       .closed = true});
        }
    };
}
