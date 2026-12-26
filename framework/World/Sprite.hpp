/**
 * @file
 * @brief A textured visual owned by a 2D world.
 * @ingroup world
 */
#pragma once

#include "World2D.hpp"

namespace Framework
{
    /**
     * @brief World sprite with independent placement and a borrowed texture.
     * @ingroup world
     * @code
     * auto& spark = world.create<Framework::Sprite>({
     *     .name = "Spark", .transform = {.scale = {4, 4}},
     *     .zIndex = 10, .appearance = {.texture = AppTextures::spark()}
     * });
     * spark.setZIndex(20);
     * @endcode
     */
    class Sprite : public Visual2D
    {
        friend class World;

    public:
        /// Settings copied when this sprite joins a world.
        struct Options
        {
            std::string_view name = {}; ///< Optional display name.
            Transform2D transform = {}; ///< Initial world placement.
            bool visible = true; ///< Whether to draw the sprite initially.
            bool hitTestable = true; ///< Allow hits anywhere inside the transformed image rectangle.
            int zIndex = 0; ///< Higher priorities draw in front.
            Graphics::SpriteAppearance appearance = {}; ///< Borrowed texture, anchor and tint.
        };

        Graphics::SpriteAppearance appearance; ///< Live properties. The texture must outlive drawing.

        /// @return A description referencing this sprite's stable members.
        Graphics::RenderData2D renderData() const override
        {
            return Graphics::SpriteRenderData{&transform, &appearance};
        }

    protected:
        /**
         * @brief Initialise all properties before World2D registers the sprite.
         * @param world Owning world.
         * @param options Initial transform, drawing priority and appearance.
         */
        Sprite(World& world, const Options& options)
            : Visual2D(world, {options.name, options.transform}, options.visible, options.hitTestable, options.zIndex),
              appearance(options.appearance) {}
    };
}
