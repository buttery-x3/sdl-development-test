/**
 * @file
 * @brief Spatial values shared by world objects and immediate drawing.
 * @ingroup core
 */
#pragma once

#include "Graphics/SDLProperties.hpp"
#include <cmath>
#include <numbers>
#include <optional>

// Drawing and picking use the same transform in opposite directions to agree on local coordinates.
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

        /**
         * @brief Describe Transform2D properties once for inspection.
         * @param type Builder for the cached Transform2D description.
         */
        static void reflect(Reflection::Builder<Transform2D>& type)
        {
            type.name("Transform2D");
            type.property("position", &Transform2D::position, {
                .description = "Location of the local origin."
            });
            type.property("scale", &Transform2D::scale, {
                .description = "Horizontal and vertical scale multipliers."
            });
            type.property("rotation", &Transform2D::rotation, {
                .description = "Clockwise rotation around the local origin.",
                .unit = Reflection::Unit::Degrees,
                .numeric = {
                    .range = Framework::NumericRange{.minimum = 0, .maximum = 360},
                    .step = 1,
                    .precision = 2
                }
            });
        }

        /**
         * @brief Scale about the local origin, rotate clockwise, then translate.
         * @param point Local coordinates relative to the origin, before scaling.
         * @return Point in the same coordinate space as position.
         */
        SDL_FPoint localToWorld(SDL_FPoint point) const
        {
            const double radians = rotation * std::numbers::pi / 180.0;
            const double c = std::cos(radians);
            const double s = std::sin(radians);
            const double x = point.x * scale.x;
            const double y = point.y * scale.y;
            return {static_cast<float>(position.x + x * c - y * s),
                    static_cast<float>(position.y + x * s + y * c)};
        }

        /**
         * @brief Undo translation, rotation and finally scale, in reverse order.
         * @param point Point in the same coordinate space as position.
         * @return Unscaled local coordinates, or no point if either scale axis is zero.
         */
        std::optional<SDL_FPoint> worldToLocal(SDL_FPoint point) const
        {
            if (scale.x == 0 || scale.y == 0)
                return std::nullopt;

            const double radians = rotation * std::numbers::pi / 180.0;
            const double c = std::cos(radians);
            const double s = std::sin(radians);
            const double x = point.x - position.x;
            const double y = point.y - position.y;
            return SDL_FPoint{static_cast<float>((x * c + y * s) / scale.x),
                              static_cast<float>((y * c - x * s) / scale.y)};
        }
    };
}
