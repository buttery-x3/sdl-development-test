/**
 * @file
 * @brief Asset identity, shared loading and deferred eviction.
 * @ingroup resources
 */
#pragma once

#include "Resource.hpp"
#include "../Scheduling/Scheduler.hpp"
#include <SDL3/SDL.h>
#include <map>
#include <memory>
#include <stdexcept>
#include <typeindex>

// Resource managers own loaded data. References determine which entries must stay resident.
namespace Framework
{
    template<class T> class ResourceRef;

    /**
     * @brief Case-sensitive path relative to assets/, independent of installation location.
     * @ingroup resources
     * Use forward slashes and exact file case on both platforms. Empty means unassigned.
     */
    class ResourceID
    {
    public:
        /// Create an unassigned ID.
        ResourceID() = default;

        /**
         * @param path Portable relative path without dot segments, drive or assets/ prefix.
         * @throws std::invalid_argument For ambiguous or non-relative paths.
         */
        explicit ResourceID(std::string path) : value(std::move(path))
        {
            if (value.empty())
                return;
            const auto bounded = "/" + value + "/";
            if (value.find_first_of("\\:") != std::string::npos || value.find('\0') != std::string::npos ||
                bounded.find("//") != std::string::npos || bounded.find("/./") != std::string::npos ||
                bounded.find("/../") != std::string::npos || value.starts_with("assets/"))
                throw std::invalid_argument("Expected an assets-relative resource ID: " + value);
        }

        /// @return Owned path suitable for display or persistence.
        const std::string& path() const { return value; }
        /// @return Whether this ID names no resource.
        bool empty() const { return value.empty(); }
        /// @return Lexical path ordering for cache keys.
        auto operator<=>(const ResourceID&) const = default;

    private:
        std::string value; ///< No platform-specific base directory.
    };

    /**
     * @brief A requested asset could not be loaded. The previous binding remains intact.
     * @ingroup resources
     */
    class ResourceError : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    /**
     * @brief Main-thread cache keyed by concrete resource type and ID.
     * @ingroup resources
     * The cache holds one strong reference. Active consumers each hold another.
     * Reacquiring a released entry before the scheduled sweep reuses it.
     * Destroy custom managers before shutting down services used by their resources.
     */
    class ResourceManager
    {
        template<class> friend class ResourceRef;
        friend class ResourceCollection;

        /// A weak observer can reach the manager only while its cache is open.
        struct Lifetime
        {
            ResourceManager& owner; ///< Stable until shutdown invalidates this token.
        };

    public:
        /// Start an empty cache and register an idle cleanup task.
        ResourceManager() : lifetime(std::make_shared<Lifetime>(Lifetime{*this})),
            sweep(Scheduling::registerTask({"Unused resources", Scheduling::Phase::EndFrame},
                                           this, &ResourceManager::collectUnused)) {}
        /// Release even if normal shutdown was skipped.
        ~ResourceManager() { shutdown(); }
        /// Registered callbacks require a stable address.
        ResourceManager(const ResourceManager&) = delete;
        /// Managers own independent caches.
        ResourceManager& operator=(const ResourceManager&) = delete;

        /// @return Number of resident assets, including those awaiting collection.
        std::size_t size() const { return cache.size(); }

        /// Evict unreferenced entries at a safe render boundary. Normally scheduled automatically.
        void collectUnused()
        {
            for (auto it = cache.begin(); it != cache.end(); )
            {
                if (it->second.use_count() == 1)
                {
                    it->second->unload();
                    it = cache.erase(it);
                }
                else
                    ++it;
            }
        }

        /// Permanently invalidate bindings and release SDL data before renderer and font shutdown.
        void shutdown() noexcept
        {
            lifetime.reset();
            sweep.reset();
            for (auto& entry : cache)
                entry.second->unload();
            cache.clear();
        }

    private:
        /**
         * @tparam T Default-constructible Resource implementation.
         * @param id Validated path or empty to unbind.
         * @return Shared resident entry. Failed loads never enter the cache.
         * @throws ResourceError When the manager is closed or loading fails.
         */
        template<class T>
        std::shared_ptr<T> acquire(const ResourceID& id)
        {
            if (!lifetime)
                throw ResourceError("Resource manager has shut down");
            if (id.empty())
                return {};
            const Key key{typeid(T), id};
            if (auto it = cache.find(key); it != cache.end())
                return std::static_pointer_cast<T>(it->second);

            std::string file = "assets/" + id.path();
            if (const char* base = SDL_GetBasePath())
                file.insert(0, base);
            auto result = std::make_shared<T>();
            Resource& resource = *result;
            try
            {
                if (!resource.load(file))
                    throw ResourceError("Failed to load " + id.path() + ": " + SDL_GetError());
                cache.emplace(key, result);
            }
            catch (...)
            {
                resource.unload();
                throw;
            }
            return result;
        }

        /// A destructor must remain safe even if allocating a scheduler queue entry fails.
        void requestSweep() noexcept
        {
            try { sweep.request(); }
            catch (const std::bad_alloc&) { /* Retry on the next release or shutdown. */ }
        }

        using Key = std::pair<std::type_index, ResourceID>; ///< Never mix loaders for the same path.
        std::map<Key, std::shared_ptr<Resource>> cache; ///< Stable resources until eviction.
        std::shared_ptr<Lifetime> lifetime; ///< Weakly observed by active bindings.
        Scheduling::TaskRegistration sweep; ///< Coalesces releases into one EndFrame pass.
    };

    /** @addtogroup resources
     *  @{
     */
    /// @return Shared manager for application assets and world objects.
    inline ResourceManager& resources()
    {
        static ResourceManager manager;
        return manager;
    }
    /** @} */
}
