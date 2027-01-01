/**
 * @file
 * @brief Ordered descriptions of objects to instantiate in a 2D world.
 * @ingroup world
 */
#pragma once

#include "ObjectDefinition.hpp"
#include "World2D.hpp"
#include "../Resources/ResourceCollection.hpp"
#include <SDL3/SDL_log.h>
#include <span>
#include <string_view>
#include <vector>

// The application owns the scene data and decides when to populate a live world.
namespace Framework
{
    /**
     * @brief A copyable collection of authored settings with no running objects or update loop.
     * @ingroup world
     * Copies own independent definitions. Editing or discarding the scene leaves earlier
     * instances untouched. Definition positions are temporary indices, never object IDs.
     * @code
     * Framework::Scene2D scene;
     * scene.add<Framework::Sprite>({
     *     .object = {.name = "Spark"}, .appearance = {.texture = {"particles/spark_2.png"}}
     * });
     * Framework::ResourceCollection preload;
     * scene.collectResources(preload);
     * if (preload.load())
     * {
     *     auto created = scene.instantiate(world);
     *     preload.unload();
     * }
     * @endcode
     * @see Graphics::RenderScene2D for the live world's cached drawing order.
     */
    class Scene2D
    {
    public:
        using Definition = ObjectDefinition<World2D>; ///< One concrete configuration accepted by World2D.

        /**
         * @brief Snapshot all live objects in creation order, preserving equal-priority drawing ties.
         * @param world Borrowed source, including hidden and nonvisual objects. Pending objects are skipped.
         * @return Independent definitions with resource IDs and no live handles or runtime identities.
         * @throws std::logic_error If a definition cannot be reconstructed. Capture errors propagate
         * without returning a partial scene or retiring any source objects.
         * @code
         * const auto snapshot = Framework::Scene2D::capture(editorWorld);
         * Framework::World2D preview;
         * snapshot.instantiate(preview);
         * @endcode
         */
        static Scene2D capture(const World2D& world)
        {
            Scene2D scene;
            scene.objects.reserve(world.count());
            world.forEachObject([&scene](const Object& object) {
                scene.add(Definition::capture(object));
            });
            return scene;
        }

        /**
         * @brief Describe an object without constructing it or loading resources.
         * @tparam T Concrete reflected object compatible with World2D.
         * @param options Typed settings copied into the scene. Omission uses the type's defaults.
         */
        template<std::derived_from<Object> T>
        void add(const typename T::Options& options = {})
        {
            add(Definition::create<T>(options));
        }

        /// @param definition Configuration to append. Pass an lvalue to copy or an rvalue to transfer.
        void add(Definition definition) { objects.push_back(std::move(definition)); }

        /**
         * @brief Erase one definition and preserve the order of the remaining entries.
         * @param index Zero-based position. Later indices shift down by one.
         * @throws std::out_of_range If the index is outside the scene.
         */
        void remove(std::size_t index)
        {
            if (index >= count())
                throw std::out_of_range("Scene2D definition index out of range");
            objects.erase(objects.begin() + index);
        }

        /// Discard all definitions without retiring any live objects.
        void clear() { objects.clear(); }
        /// @return Number of authored definitions.
        std::size_t count() const { return objects.size(); }
        /// @return True when instantiation would add no objects.
        bool empty() const { return objects.empty(); }

        /**
         * @param index Zero-based position in creation order.
         * @return Editable definition. Reacquire references after structural changes.
         * @throws std::out_of_range If the index is outside the scene.
         */
        Definition& at(std::size_t index) & { return objects.at(index); }

        /**
         * @param index Zero-based position in creation order.
         * @return Read-only definition. Reacquire references after structural changes.
         * @throws std::out_of_range If the index is outside the scene.
         */
        const Definition& at(std::size_t index) const & { return objects.at(index); }
        /// A temporary scene cannot lend its definitions.
        const Definition& at(std::size_t) const && = delete;

        /// @return Read-only view in insertion order. Reacquire after adding, removing or clearing.
        std::span<const Definition> definitions() const & { return objects; }
        /// A temporary scene cannot lend its storage.
        std::span<const Definition> definitions() const && = delete;

        /**
         * @brief Discover current dependencies without loading them or caching the result.
         * @param resources Unloaded collection to extend. Existing requirements are preserved
         * and duplicates coalesced. Use a fresh collection for an exact snapshot after edits.
         */
        void collectResources(ResourceCollection& resources) const
        {
            for (const auto& definition : objects)
                resources.collect(definition.properties());
        }

        /**
         * @brief Append independent objects in definition order, preserving ties in visual priority.
         * @param world Destination owner. Existing contents are retained. Preloading is optional.
         * @return Non-owning handles in definition order. Discarding them leaves the instances alive.
         * @throws ResourceError If a resource fails to activate. Other creation errors also propagate.
         * @note On failure, retire objects returned by this call in reverse order. Lookup and
         * rendering exclude them immediately. The world releases storage at EndFrame.
         * This cannot undo arbitrary side effects of user constructors or retirement callbacks.
         */
        std::vector<ObjectHandle<>> instantiate(World2D& world) const
        {
            std::vector<ObjectHandle<>> created;
            // Allocate before publication so recording a successful creation cannot grow the vector.
            created.reserve(count());
            for (const auto& definition : objects)
            {
                std::string_view type = "<empty>";
                try
                {
                    type = definition.typeName();
                    created.push_back(definition.instantiate(world).handle());
                }
                catch (...)
                {
                    rollback(created);
                    SDL_Log("Scene2D: failed to instantiate object %" SDL_PRIu64 " (%.*s)",
                            static_cast<Uint64>(created.size() + 1), static_cast<int>(type.size()), type.data());
                    throw;
                }
            }
            return created;
        }

        /**
         * @brief Load into the same world, retiring its previous objects only after creation succeeds.
         * @param world Stable destination borrowed by viewports and other consumers.
         * @throws ResourceError If an asset fails to load. Other creation errors also propagate.
         * @note instantiate() rolls back failed additions before any old objects are retired.
         * Both sets coexist briefly. Call between updates, outside object traversal. Old handles
         * expire immediately on retirement, with storage released at EndFrame. An empty scene
         * clears the world. Custom constructor side effects and failures during retirement
         * cannot be rolled back.
         * @code
         * scene.replaceContents(world); // Open
         * extra.instantiate(world);     // Append
         * @endcode
         */
        void replaceContents(World2D& world) const
        {
            std::vector<ObjectHandle<>> previous;
            previous.reserve(world.count());
            world.forEachObject([&previous](const Object& object) {
                previous.push_back(object.handle());
            });

            instantiate(world);

            // clear() would also retire the objects we just created.
            for (const auto& handle : previous)
                if (auto* object = handle.get())
                    object->destroy();
        }

    private:
        /**
         * @brief Attempt every retirement even if a custom retirement hook throws.
         * @param created Successfully returned handles from the failing call only.
         */
        static void rollback(const std::vector<ObjectHandle<>>& created) noexcept
        {
            for (auto it = created.rbegin(); it != created.rend(); ++it)
            {
                try
                {
                    if (auto* object = it->get())
                        object->destroy();
                }
                catch (...)
                {
                    SDL_Log("Scene2D: retirement failed during rollback");
                }
            }
        }

        std::vector<Definition> objects; ///< Authored order also determines creation order.
    };
}
