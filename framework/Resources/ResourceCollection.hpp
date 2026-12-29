/**
 * @file
 * @brief Ownership and ordered loading for a group of resources.
 * @ingroup core
 */
#pragma once

#include "Resource.hpp"
#include <SDL3/SDL.h>
#include <memory>
#include <vector>

// Register dependencies first. The collection unloads resources in reverse order.
namespace Framework
{
    /**
     * @brief Own resource definitions and load their files in registration order.
     * @ingroup core
     * @code
     * inline Framework::ResourceCollection core;
     * inline auto& regular = core.create<Graphics::Font>("assets/fonts/Inter-Regular.ttf");
     * // Call core.load() in loadResources() and core.unload() in unloadResources().
     * @endcode
     */
    class ResourceCollection
    {
    public:
        /// Start empty. Creating the collection does not require SDL.
        ResourceCollection() = default;
        /// Keep ownership and the loaded count together for the lifetime of the collection.
        ResourceCollection(const ResourceCollection&) = delete;
        /// Prevent replacement while other code holds references to resource definitions.
        ResourceCollection& operator=(const ResourceCollection&) = delete;

        /**
         * @brief Register an asset for the next load without performing file I/O.
         * @tparam T Concrete Resource subclass.
         * @tparam Args Constructor argument types.
         * @param args Arguments forwarded to the resource constructor.
         * @return Reference valid for the collection's lifetime, even across reloads.
         */
        template<typename T, typename... Args>
        T& create(Args&&... args)
        {
            auto resource = std::make_unique<T>(std::forward<Args>(args)...);
            auto& result = *resource;
            resources.push_back(std::move(resource));
            return result;
        }

        /**
         * @brief Load outstanding assets relative to SDL's base path after graphics startup.
         * @return True when all assets are ready. Failure unloads the entire collection,
         * including the failed resource, so a later call can retry from the beginning.
         * @warning Finish loading before handing out borrowed data to consumers.
         */
        bool load()
        {
            std::string base;
            if (const char* path = SDL_GetBasePath())
                base = path;

            while (loaded < resources.size())
            {
                auto& resource = *resources[loaded];
                if (!resource.load(base + resource.path))
                {
                    resource.unload();
                    unload();
                    return false;
                }
                ++loaded;
            }
            return true;
        }

        /**
         * @brief Release loaded data in reverse order. Repeated calls are safe.
         * @pre Destroy consumers first and keep SDL services alive until this returns.
         */
        void unload()
        {
            while (loaded > 0)
                resources[--loaded]->unload();
        }

    private:
        std::vector<std::unique_ptr<Resource>> resources; ///< Definitions in creation order.
        std::size_t loaded = 0; ///< Number of consecutive ready resources at the start of the list.
    };
}
