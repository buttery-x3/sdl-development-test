/**
 * @file
 * @brief Draw individual textured sprites in renderer coordinates.
 * @ingroup graphics
 */
#pragma once

#include "Graphics.hpp"
#include "Texture.hpp"
#include "../Resources/ResourceRef.hpp"
#include "../Transform2D.hpp"
#include <array>

// Standalone sprites and world renderers share the same appearance and transform calculations.
namespace Graphics
{
    /**
     * @brief Image properties reusable across transforms. The anchor maps the image onto the local origin.
     * @ingroup graphics
     */
    struct SpriteAppearance
    {
        Framework::ResourceRef<Texture> texture = {}; ///< Activated by World or explicitly for immediate drawing.
        SDL_FPoint anchor = {0.5f, 0.5f}; ///< Rotation pivot in image fractions, from (0,0) top left to (1,1) bottom right.
        SDL_Color colour = {255, 255, 255, 255}; ///< RGBA multipliers. Opaque white preserves the source image.

        /**
         * @brief Describe SpriteAppearance properties once for inspection.
         * @param type Builder for the cached SpriteAppearance description.
         */
        static void reflect(Reflection::Builder<SpriteAppearance>& type)
        {
            type.name("SpriteAppearance");
            type.property("texture", &SpriteAppearance::texture);
            type.property("anchor", &SpriteAppearance::anchor, {
                .description = "Pivot in image fractions. (0, 0) is the top left and (1, 1) the bottom right."
            });
            type.property("colour", &SpriteAppearance::colour);
        }

        /// @return Unscaled image rectangle relative to the anchor, or an empty rectangle without a texture.
        SDL_FRect localBounds() const
        {
            auto* image = texture.get();
            if (!image)
                return {};
            const float width = static_cast<float>(image->get()->w);
            const float height = static_cast<float>(image->get()->h);
            return {-anchor.x * width, -anchor.y * height, width, height};
        }

        /**
         * @brief Transform the four image corners without drawing anything.
         * @param transform Placement of the image anchor.
         * @return Local top left, top right, bottom right and bottom left in world coordinates.
         */
        std::array<SDL_FPoint, 4> worldCorners(const Framework::Transform2D& transform) const
        {
            const auto area = localBounds();
            return {transform.localToWorld({area.x, area.y}),
                    transform.localToWorld({area.x + area.w, area.y}),
                    transform.localToWorld({area.x + area.w, area.y + area.h}),
                    transform.localToWorld({area.x, area.y + area.h})};
        }
    };

    /**
     * @brief Standalone drawable with explicit texture activation and no world membership.
     * @ingroup graphics
     */
    struct Sprite
    {
        Framework::Transform2D transform = {}; ///< Placement of the image anchor in renderer coordinates.
        SpriteAppearance appearance = {}; ///< Image, anchor and tint copied by value.
    };

    /** @addtogroup graphics
     *  @{
     */

    /**
     * @brief Draw a complete image at a supplied transform on the main thread.
     * @param transform Renderer-space anchor position, nonnegative scale and clockwise rotation.
     * @param appearance Image and tint with an active texture created for target.
     * @param target Borrowed renderer, defaulting to the framework renderer.
     * @return True on success, including an invisible or unassigned sprite. Check SDL_GetError() on failure.
     * @note Draw order controls overlap. Restore shared texture modulation even if rendering fails.
     * @code
     * Graphics::SpriteAppearance image{.texture = {"particles/spark_2.png"}};
     * image.texture.activate();
     * Graphics::draw({.position = {120, 80}, .rotation = 45}, image);
     * @endcode
     */
    inline bool draw(const Framework::Transform2D& transform, const SpriteAppearance& appearance,
                     SDL_Renderer* target = renderer())
    {
        if (appearance.texture.id().empty())
            return true;
        auto* image = appearance.texture.get();
        if (!image)
            return SDL_SetError("Activate the sprite texture before drawing");
        auto* texture = image->get();
        if (transform.scale.x < 0 || transform.scale.y < 0)
            return SDL_SetError("Sprite scale must be nonnegative");
        if (!appearance.colour.a || !transform.scale.x || !transform.scale.y)
            return true;

        const auto area = appearance.localBounds();
        // SDL measures the pivot from the destination's top left, after scaling.
        const SDL_FPoint pivot{-area.x * transform.scale.x, -area.y * transform.scale.y};
        const SDL_FRect destination{transform.position.x - pivot.x, transform.position.y - pivot.y,
                                    area.w * transform.scale.x, area.h * transform.scale.y};

        SDL_FColor previous;
        if (!SDL_GetTextureColorModFloat(texture, &previous.r, &previous.g, &previous.b) ||
            !SDL_GetTextureAlphaModFloat(texture, &previous.a))
            return false;

        const auto tint = appearance.colour;
        const bool drawn = SDL_SetTextureColorMod(texture, tint.r, tint.g, tint.b) &&
                           SDL_SetTextureAlphaMod(texture, tint.a) &&
                           SDL_RenderTextureRotated(target, texture, nullptr, &destination,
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
