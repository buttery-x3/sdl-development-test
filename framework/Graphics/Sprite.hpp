/**
 * @file
 * @brief Draw individual textured sprites in renderer coordinates.
 * @ingroup graphics
 */
#pragma once

#include "Graphics.hpp"
#include "../Transform2D.hpp"

namespace Graphics
{
    /** @addtogroup graphics
     *  @{
     */

    /// Image properties reusable across transforms. The anchor maps the image onto the local origin.
    struct SpriteAppearance
    {
        SDL_Texture* texture = nullptr; ///< Borrowed from a loaded Texture. Stop drawing before unload.
        SDL_FPoint anchor = {0.5f, 0.5f}; ///< Rotation pivot in image fractions, from (0,0) top left to (1,1) bottom right.
        SDL_Color colour = {255, 255, 255, 255}; ///< RGBA multipliers. Opaque white preserves the source image.
    };

    /// Standalone drawable with no world membership or resource ownership.
    struct Sprite
    {
        Framework::Transform2D transform = {}; ///< Placement of the image anchor in renderer coordinates.
        SpriteAppearance appearance = {}; ///< Image, anchor and tint copied by value.
    };

    /**
     * @brief Draw a complete image at a supplied transform on the main thread.
     * @param transform Renderer-space anchor position, nonnegative scale and clockwise rotation.
     * @param appearance Image and tint borrowing a texture created for the framework renderer.
     * @return True on success, including an invisible sprite. Check SDL_GetError() on failure.
     * @note Draw order controls overlap. Restore shared texture modulation even if rendering fails.
     * @code
     * Graphics::draw({.position = {120, 80}, .rotation = 45}, {.texture = AppTextures::spark()});
     * @endcode
     */
    inline bool draw(const Framework::Transform2D& transform, const SpriteAppearance& appearance)
    {
        auto* texture = appearance.texture;
        if (!texture)
            return SDL_SetError("Sprite requires a loaded texture");
        if (transform.scale.x < 0 || transform.scale.y < 0)
            return SDL_SetError("Sprite scale must be nonnegative");
        if (!appearance.colour.a || !transform.scale.x || !transform.scale.y)
            return true;

        const float width = texture->w * transform.scale.x;
        const float height = texture->h * transform.scale.y;
        // SDL measures the pivot from the destination's top left, after scaling.
        const SDL_FPoint pivot{width * appearance.anchor.x, height * appearance.anchor.y};
        const SDL_FRect destination{transform.position.x - pivot.x, transform.position.y - pivot.y, width, height};

        SDL_FColor previous;
        if (!SDL_GetTextureColorModFloat(texture, &previous.r, &previous.g, &previous.b) ||
            !SDL_GetTextureAlphaModFloat(texture, &previous.a))
            return false;

        const auto tint = appearance.colour;
        const bool drawn = SDL_SetTextureColorMod(texture, tint.r, tint.g, tint.b) &&
                           SDL_SetTextureAlphaMod(texture, tint.a) &&
                           SDL_RenderTextureRotated(renderer(), texture, nullptr, &destination,
                                                    transform.rotation, &pivot, SDL_FLIP_NONE);

        const bool colourRestored = SDL_SetTextureColorModFloat(texture, previous.r, previous.g, previous.b);
        const bool alphaRestored = SDL_SetTextureAlphaModFloat(texture, previous.a);
        return drawn && colourRestored && alphaRestored;
    }

    /**
     * @brief Draw a standalone sprite using its stored transform and appearance.
     * @param sprite Borrowed for this draw only.
     * @return True on success. Check SDL_GetError() on failure.
     */
    inline bool draw(const Sprite& sprite)
    {
        return draw(sprite.transform, sprite.appearance);
    }

    /** @} */
}
