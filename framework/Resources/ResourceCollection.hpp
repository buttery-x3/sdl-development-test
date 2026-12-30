/**
 * @file
 * @brief Optional preload groups for applications and scenes.
 * @ingroup resources
 */
#pragma once

#include "ResourceRef.hpp"
#include <vector>

// A group retains the same entries as live objects and releases only its own claims.
namespace Framework
{
    /**
     * @brief Accumulate unique typed dependencies, then retain them together.
     * @ingroup resources
     * Group entries stay at stable addresses. Unload before changing the dependency list.
     * @code
     * Framework::ResourceCollection scene;
     * scene.collect(Reflection::view(draft));
     * if (scene.load())
     *     world.create<Framework::Sprite>(draft);
     * scene.unload();
     * @endcode
     */
    class ResourceCollection
    {
    public:
        /**
         * @tparam T Concrete loader.
         * @param path ID relative to assets/.
         * @return Stable group reference valid until group destruction. Access data after load().
         */
        template<class T>
        const ResourceRef<T>& add(std::string path)
        {
            return static_cast<const ResourceRef<T>&>(include(ResourceRef<T>{std::move(path)}));
        }

        /**
         * @brief Copy dependencies from stored fields without retaining their owner or loading files.
         * @param root Reflected draft or live object, including const views.
         */
        void collect(const Reflection::Value& root)
        {
            visitResources(root, [&](const Reflection::Value& field) {
                const auto& reference = *field.get<ResourceReference>();
                if (!reference.id().empty())
                    include(reference);
            });
        }

        /// @return Number of distinct typed requirements.
        std::size_t size() const { return entries.size(); }

        /**
         * @brief Retain all entries synchronously. Repeated loads on the same manager are harmless.
         * @param manager Cache shared with the intended consumers.
         * @return False after rolling back this group's claims on a load failure.
         * @throws std::logic_error If switching managers without unloading.
         */
        bool load(ResourceManager& manager = resources())
        {
            if (auto current = owner.lock(); current && &current->owner != &manager)
                throw std::logic_error("Unload the resource group before changing managers");
            try
            {
                for (auto& entry : entries)
                    entry->activate(manager);
                owner = manager.lifetime;
                return true;
            }
            catch (const ResourceError& error)
            {
                unload();
                SDL_Log("%s", error.what());
                return false;
            }
            catch (...)
            {
                unload();
                throw;
            }
        }

        /// Drop all claims in reverse order, retaining the dependency list for reuse.
        void unload() noexcept
        {
            for (auto it = entries.rbegin(); it != entries.rend(); ++it)
                (*it)->deactivate();
            owner.reset();
        }

    private:
        /**
         * @param reference Typed requirement to copy once.
         * @return Existing or newly owned inactive reference.
         */
        const ResourceReference& include(const ResourceReference& reference)
        {
            if (!owner.expired())
                throw std::logic_error("Unload the resource group before adding dependencies");
            if (reference.id().empty())
                throw std::invalid_argument("A preload requires a nonempty resource ID");
            for (const auto& entry : entries)
            {
                const auto& existing = *entry;
                if (typeid(existing) == typeid(reference) && existing.id() == reference.id())
                    return existing;
            }
            return *entries.emplace_back(reference.clone());
        }

        std::vector<std::unique_ptr<ResourceReference>> entries; ///< Unique requirements in insertion order.
        std::weak_ptr<ResourceManager::Lifetime> owner; ///< Expires on manager shutdown.
    };
}
