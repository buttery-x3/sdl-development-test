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

        /// Initial spatial properties copied into the object.
        struct Options
        {
            std::string_view name = {}; ///< Optional non-unique label.
            Transform2D transform = {}; ///< Initial world-space position, scale and rotation.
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
            type.property("transform", &Object2D::transform);
        }

        /// @return Concrete description when inspected through a base reference.
        const Reflection::Type& reflectedType() const override { return Reflection::typeOf<Object2D>(); }

    protected:
        /**
         * @brief Copy spatial properties during World2D::create().
         * @param world Owner checked by the creation template.
         * @param options Initial properties.
         */
        Object2D(World& world, const Options& options)
            : Object(world, {options.name}), transform(options.transform) {}
    };
}
