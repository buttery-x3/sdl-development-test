/**
 * @file
 * @brief Two-dimensional objects and their owning environment.
 * @ingroup world
 */
#pragma once

#include "World.hpp"
#include "../Transform2D.hpp"
#include <concepts>

namespace Framework
{
    class World2D;

    /**
     * @brief Spatial object with an inherent 2D transform and drawing properties.
     * @ingroup world
     * Coordinates use positive X to the right and positive Y down. No rendering
     * or parenting is implied. A future renderer can read these properties.
     */
    class Object2D : public Object
    {
        friend class World;

    public:
        using WorldType = World2D; ///< Requires a two-dimensional world.

        /// Initial transform and drawing properties, copied into the object.
        struct Options
        {
            std::string_view name = {}; ///< Optional non-unique label.
            Transform2D transform = {}; ///< Initial world-space position, scale and rotation.
            bool visible = true; ///< Initial visibility.
            int zIndex = 0; ///< Higher values indicate foreground placement.
        };

        Transform2D transform; ///< World-space placement independent of any camera or canvas.
        bool visible; ///< Drawing preference independent of object lifetime.

        /// @return Signed drawing priority, independent of the object's storage slot.
        int zIndex() const { return depth; }

        /**
         * @brief Set drawing priority without changing identity or storage order.
         * @param value Higher values belong in front of lower values.
         */
        void setZIndex(int value) { depth = value; }

    protected:
        /**
         * @brief Copy spatial properties during World2D::create().
         * @param world Owner checked by the creation template.
         * @param options Initial properties.
         */
        Object2D(World& world, const Options& options)
            : Object(world, {options.name}), transform(options.transform),
              visible(options.visible), depth(options.zIndex) {}

    private:
        int depth; ///< Stored priority. The world itself never sorts or renders objects.
    };

    /**
     * @brief Own plain objects and 2D objects independently of presentation.
     * @ingroup world
     * @code
     * Framework::World2D world;
     * auto& sun = world.create<Framework::Object2D>({.name = "Sun", .transform = {.position = {100, 50}}});
     * auto selection = sun.handle<Framework::Object2D>();
     * if (auto* object = selection.get())
     *     object->transform.rotation = 45;
     * @endcode
     */
    class World2D : public World
    {
    public:
        /**
         * @brief Create an object compatible with this world.
         * @tparam T Object subclass whose WorldType is World or World2D.
         * @param options Initial settings passed to the object's constructor.
         * @return Borrowed reference. Keep a handle for access across destruction sweeps.
         */
        template<std::derived_from<Object> T>
        T& create(const typename T::Options& options = {})
        {
            static_assert(std::derived_from<World2D, typename T::WorldType>,
                          "This object requires a different world type.");
            return createObject<T>(options);
        }
    };
}
