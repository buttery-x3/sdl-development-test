/**
 * @file
 * @brief External reflection descriptions for shared SDL coordinates and colours.
 * @ingroup graphics
 */
#pragma once

#include "../Reflection/Reflection.hpp"
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_pixels.h>

// External descriptions expose SDL members without requiring wrapper types or changes to SDL.
namespace Reflection
{
    /**
     * @brief Expose both coordinates in their owner's units.
     * @ingroup graphics
     * @param type Builder for SDL floating-point coordinates.
     */
    template<>
    inline void describe(Builder<SDL_FPoint>& type)
    {
        type.name("SDL_FPoint");
        type.property("x", &SDL_FPoint::x);
        type.property("y", &SDL_FPoint::y);
    }

    /**
     * @brief Expose each eight-bit tint channel independently.
     * @ingroup graphics
     * @param type Builder for an SDL RGBA colour.
     */
    template<>
    inline void describe(Builder<SDL_Color>& type)
    {
        type.name("SDL_Color");
        const Framework::NumericSettings channel{
            .limits = {.minimum = 0, .maximum = 255},
            .step = 1
        };
        type.property("r", &SDL_Color::r, {.displayName = "Red", .numeric = channel});
        type.property("g", &SDL_Color::g, {.displayName = "Green", .numeric = channel});
        type.property("b", &SDL_Color::b, {.displayName = "Blue", .numeric = channel});
        type.property("a", &SDL_Color::a, {.displayName = "Alpha", .numeric = channel});
    }
}
