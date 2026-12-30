/**
 * @file
 * @brief Two-dimensional objects and their owning environment.
 * @ingroup world
 */
#pragma once

#include "Object2D.hpp"
#include "ObjectDefinition.hpp"
#include "../Graphics/RenderScene2D.hpp"
#include <concepts>

// World2D owns the objects and registers their visuals with the scene shared by renderers.
namespace Framework
{
    /**
     * @brief Own plain objects and 2D objects independently of presentation.
     * @ingroup world
     * @code
     * Framework::World2D world;
     * auto& sun = world.create<Framework::Object2D>({.object = {.name = "Sun"}, .transform = {.position = {100, 50}}});
     * auto selection = sun.handle<Framework::Object2D>();
     * if (auto* object = selection.get())
     *     object->transform.rotation = 45;
     * @endcode
     */
    class World2D : public World
    {
    public:
        /// @return The visual registrations shared by renderers viewing this world.
        Graphics::RenderScene2D& renderScene() { return scene; }

        /**
         * @brief Register its capture factory and create an object compatible with this world.
         * @tparam T Object subclass with its own static reflect() and WorldType of World or World2D.
         * @param options Initial settings passed to the object's constructor.
         * @return Borrowed reference. Keep a handle for access across destruction sweeps.
         * @throws std::logic_error Before construction if the description or its reflected base chain is invalid.
         */
        template<std::derived_from<Object> T>
        T& create(const typename T::Options& options = {})
        {
            static_assert(std::derived_from<World2D, typename T::WorldType>,
                          "This object requires a different world type.");
            ObjectDefinition<World2D>::registerCapture<T>();
            auto& object = createObject<T>(options);
            if constexpr (std::derived_from<T, Visual2D>)
                scene.attach(object);
            return object;
        }

    private:
        Graphics::RenderScene2D scene; ///< Released before the base world destroys its objects.
    };
}
