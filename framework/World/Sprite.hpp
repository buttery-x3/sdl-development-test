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
     * @brief World sprite with independent placement and an active texture reference.
     * @ingroup world
     * @code
     * auto& spark = world.create<Framework::Sprite>({
     *     .object = {.name = "Spark"}, .transform = {.scale = {4, 4}},
     *     .visual = {.zIndex = 10}, .appearance = {.texture = Editor::Textures::spark}
     * });
     * spark.setZIndex(20);
     * @endcode
     */
    class Sprite : public Visual2D
    {
        friend class World;

    public:
        /**
         * @brief Settings copied when this sprite joins a world. The draft stores only an ID.
         * @code
         * Framework::Sprite::Options draft;
         * auto options = Reflection::view(draft);
         * options.read("visual").set(Framework::Visual2D::zIndexProperty, 10);
         * @endcode
         */
        struct Options
        {
            ObjectOptions object = {}; ///< Common editable object settings.
            Transform2D transform = {}; ///< Initial world placement.
            VisualOptions visual = {}; ///< Initial visibility, picking and drawing priority.
            Graphics::SpriteAppearance appearance = {}; ///< Texture ID, anchor and tint.

            /**
             * @brief Describe Sprite.Options properties once for inspection.
             * @param type Builder for the cached Sprite.Options description.
             */
            static void reflect(Reflection::Builder<Options>& type)
            {
                type.name("Sprite.Options");
                type.property("object", &Options::object);
                type.property("transform", &Options::transform);
                type.property("visual", &Options::visual);
                type.property("appearance", &Options::appearance);
            }
        };

        Graphics::SpriteAppearance appearance; ///< Live assignments acquire replacement textures before release.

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
            : Visual2D(world, options.object, options.transform, options.visual),
              appearance(options.appearance) {}
    };
}
