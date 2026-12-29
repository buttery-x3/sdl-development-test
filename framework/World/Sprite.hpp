/**
 * @file
 * @brief A textured visual owned by a 2D world.
 * @ingroup world
 */
#pragma once

#include "World2D.hpp"

// Creation copies the appearance into the sprite. The texture itself remains owned by its resource.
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

            /**
             * @brief Describe Sprite.Options properties once for inspection.
             * @param type Builder for the cached Sprite.Options description.
             */
            static void reflect(Reflection::Builder<Options>& type)
            {
                type.name("Sprite.Options");
                type.readOnly("name", &Options::name);
                type.property("transform", &Options::transform);
                type.property(Visual2D::visibleProperty, &Options::visible);
                type.property(Visual2D::hitTestableProperty, &Options::hitTestable);
                type.property(Visual2D::zIndexProperty, &Options::zIndex);
                type.property("appearance", &Options::appearance);
            }
        };

        Graphics::SpriteAppearance appearance; ///< Live properties. The texture must outlive drawing.

        /**
         * @brief Describe Sprite properties once for inspection.
         * @param type Builder for the cached Sprite description.
         */
        static void reflect(Reflection::Builder<Sprite>& type)
        {
            type.name("Sprite");
            type.base<Visual2D>();
            type.property("appearance", &Sprite::appearance);
        }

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
