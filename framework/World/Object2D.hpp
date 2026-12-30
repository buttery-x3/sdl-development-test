/**
 * @file
 * @brief Spatial objects shared by visual and non-visual world features.
 * @ingroup world
 */
#pragma once

#include "World.hpp"
#include "../Transform2D.hpp"

// Object2D adds a transform to object identity. Visual2D adds the ability to participate in rendering.
namespace Framework
{
    class World2D;

    /**
     * @brief World member with a transform. Drawing is optional through Visual2D.
     * @ingroup world
     */
    class Object2D : public Object
    {
        friend class World;

    public:
        using WorldType = World2D; ///< Requires a two-dimensional world.
        /// Capture the complete authored transform as one value.
        inline static const Reflection::PropertyDefinition<Transform2D> transformProperty{.name = "transform"};

        /// Initial spatial properties copied into the object.
        struct Options
        {
            ObjectOptions object = {}; ///< Common editable object settings.
            Transform2D transform = {}; ///< Initial world-space position, scale and rotation.

            /// @param type Describe both sibling groups for spatial drafts.
            static void reflect(Reflection::Builder<Options>& type)
            {
                type.name("Object2D.Options");
                type.property("object", &Options::object);
                type.property(transformProperty, &Options::transform);
            }
        };

        Transform2D transform; ///< World-space placement independent of any camera or canvas.

        /**
         * @brief Describe Object2D properties once for inspection.
         * @param type Builder for the cached Object2D description.
         */
        static void reflect(Reflection::Builder<Object2D>& type)
        {
            type.name("Object2D");
            type.base<Object>();
            type.property(transformProperty, &Object2D::transform);
        }

    protected:
        /**
         * @brief Copy spatial properties during World2D::create().
         * @param world Owner checked by the creation template.
         * @param object Common settings forwarded to Object.
         * @param placement World-space transform copied to the live object.
         */
        Object2D(World& world, const ObjectOptions& object, const Transform2D& placement)
            : Object(world, object), transform(placement) {}

        /**
         * @param world Owning two-dimensional world.
         * @param options Complete spatial draft.
         */
        Object2D(World& world, const Options& options)
            : Object2D(world, options.object, options.transform) {}
    };
}
