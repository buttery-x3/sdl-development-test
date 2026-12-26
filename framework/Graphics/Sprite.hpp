/**
 * @file
 * @brief Draw individual textured sprites in renderer coordinates.
 * @ingroup graphics
 */
#pragma once

#include "Graphics.hpp"

namespace Graphics
{
    /** @addtogroup graphics
     *  @{
     */

    /// A drawable instance. Copying it shares the image and copies the appearance by value.
    struct Sprite
    {
        SDL_Texture* texture = nullptr; ///< Borrowed from a loaded Texture. Stop drawing before unload.
        SDL_FPoint position = {}; ///< Anchor location in renderer coordinates, independent of UI canvases.
        SDL_FPoint scale = {1, 1}; ///< Nonnegative multipliers of the texture's native width and height.
        SDL_FPoint anchor = {0.5f, 0.5f}; ///< Rotation pivot in image fractions, from (0,0) top left to (1,1) bottom right.
        double rotation = 0; ///< Clockwise degrees around the anchor.
        SDL_Color colour = {255, 255, 255, 255}; ///< RGBA multipliers. Opaque white preserves the source image.
    };

    /**
     * @brief Draw the whole image with the sprite's transform and tint on the main thread.
     * @param sprite Instance borrowing a texture created for the framework renderer.
     * @return True on success, including an invisible sprite. Check SDL_GetError() on failure.
     * @note Draw order controls overlap. Restore shared texture modulation even if rendering fails.
     * @code
     * Graphics::draw({.texture = AppTextures::spark(), .position = {120, 80}, .rotation = 45});
     * @endcode
     */
    inline bool draw(const Sprite& sprite)
    {
        auto* texture = sprite.texture;
        if (!texture)
            return SDL_SetError("Sprite requires a loaded texture");
        if (sprite.scale.x < 0 || sprite.scale.y < 0)
            return SDL_SetError("Sprite scale must be nonnegative");
        if (!sprite.colour.a || !sprite.scale.x || !sprite.scale.y)
            return true;

        const float width = texture->w * sprite.scale.x;
        const float height = texture->h * sprite.scale.y;
        // SDL measures the pivot from the destination's top left, after scaling.
        const SDL_FPoint pivot{width * sprite.anchor.x, height * sprite.anchor.y};
        const SDL_FRect destination{sprite.position.x - pivot.x, sprite.position.y - pivot.y, width, height};

        SDL_FColor previous;
        if (!SDL_GetTextureColorModFloat(texture, &previous.r, &previous.g, &previous.b) ||
            !SDL_GetTextureAlphaModFloat(texture, &previous.a))
            return false;

        const auto tint = sprite.colour;
        const bool drawn = SDL_SetTextureColorMod(texture, tint.r, tint.g, tint.b) &&
                           SDL_SetTextureAlphaMod(texture, tint.a) &&
                           SDL_RenderTextureRotated(renderer(), texture, nullptr, &destination,
                                                    sprite.rotation, &pivot, SDL_FLIP_NONE);

        const bool colourRestored = SDL_SetTextureColorModFloat(texture, previous.r, previous.g, previous.b);
        const bool alphaRestored = SDL_SetTextureAlphaModFloat(texture, previous.a);
        return drawn && colourRestored && alphaRestored;
    }

    /** @} */
}
