/**
 * @file
 * @brief Typed resource properties shared by drafts and live consumers.
 * @ingroup resources
 */
#pragma once

#include "ResourceManager.hpp"
#include "../Reflection/Reflection.hpp"

// The registered base lets ordinary reflection discover any ResourceRef specialization.
namespace Framework
{
    /**
     * @brief Common operations for walking dependencies without knowing their concrete loader.
     * @ingroup resources
     */
    class ResourceReference
    {
    public:
        /// Release a type-erased preload entry.
        virtual ~ResourceReference() = default;
        /// @return Identity whether loaded or inactive.
        virtual const ResourceID& id() const = 0;
        /// @brief Change identity through a reflected base view, preserving the resource type.
        /// @param next Validated ID. Inactive references perform no I/O.
        /// @throws ResourceError If an active reference cannot acquire the replacement.
        virtual void setID(ResourceID next) = 0;
        /// @return A new inactive requirement of the same resource type.
        virtual std::unique_ptr<ResourceReference> clone() const = 0;
        /// @param manager Cache to join, even when the current ID is empty.
        virtual void activate(ResourceManager& manager) = 0;
        /// Release ownership while remembering the ID.
        virtual void deactivate() noexcept = 0;
        /// @param type Common leaf for runtime discovery.
        static void reflect(Reflection::Builder<ResourceReference>& type) { type.name("ResourceReference"); }
    };

    /**
     * @brief A typed asset ID that can retain a loaded resource on behalf of its owner.
     * @ingroup resources
     * @tparam T Concrete resource, such as Graphics::Texture.
     * Construction from another reference copies only its ID, including from rvalues.
     * Assignment preserves the destination's activation. An active empty field is ready
     * to resolve a later assignment. Activate standalone drawables before rendering.
     * @code
     * Framework::ResourceRef<Graphics::Texture> image{"particles/spark_2.png"};
     * image.activate();
     * image = {};
     * @endcode
     */
    template<class T>
    class ResourceRef final : public ResourceReference
    {
    public:
        /// Create an inactive, empty field.
        ResourceRef() = default;
        /// @param path Path relative to assets/. Performs no I/O.
        ResourceRef(std::string path) : identity(std::move(path)) {}
        /// @param id Validated resource identity.
        ResourceRef(ResourceID id) : identity(std::move(id)) {}
        /// @param other Only copy identity so drafts never silently retain loaded data.
        ResourceRef(const ResourceRef& other) : identity(other.identity) {}
        /// Give up this owner's claim before the next collection.
        ~ResourceRef() override { deactivate(); }

        /**
         * @param other Source of the new ID. Its manager and ownership stay with it.
         * @return This field, still attached to its original manager if active.
         * @throws ResourceError If acquiring the replacement fails. The old asset stays bound.
         */
        ResourceRef& operator=(const ResourceRef& other)
        {
            if (identity != other.identity)
            {
                auto next = other.identity;
                if (auto token = manager.lock())
                    replace(token->owner, next);
                identity = std::move(next);
            }
            return *this;
        }

        /// @return Stable identity until reassignment.
        const ResourceID& id() const override { return identity; }
        /// @param next New asset identity, with the same activation rules as typed assignment.
        void setID(ResourceID next) override { *this = ResourceRef(std::move(next)); }
        /// @return A detached copy for a preload group.
        std::unique_ptr<ResourceReference> clone() const override { return std::make_unique<ResourceRef>(*this); }
        /// @return Whether future assignments automatically acquire from a live manager.
        bool active() const { return !manager.expired(); }
        /// @return Borrowed resource until release, replacement or shutdown. No load or map lookup.
        T* get() const { return active() ? entry.get() : nullptr; }
        /// @return Whether the resource is available now.
        explicit operator bool() const { return get() != nullptr; }

        /// @param owner Manager that should resolve this property now and on future assignments.
        void activate(ResourceManager& owner = resources()) override
        {
            if (auto current = manager.lock(); !current || &current->owner != &owner)
                replace(owner, identity);
        }

        /// Return to identity-only mode. The last release requests deferred eviction.
        void deactivate() noexcept override
        {
            // Only the cache and this field remain. A later acquisition can still cancel eviction.
            if (entry && entry.use_count() == 2)
                if (auto token = manager.lock())
                    token->owner.requestSweep();
            entry.reset();
            manager.reset();
        }

        /// @param type Register the common base so dependency traversal works for new loaders.
        static void reflect(Reflection::Builder<ResourceRef>& type)
        {
            type.name("ResourceRef");
            type.template base<ResourceReference>();
        }

    private:
        /**
         * @param owner Destination cache.
         * @param next Identity to acquire before releasing the old entry.
         */
        void replace(ResourceManager& owner, const ResourceID& next)
        {
            auto replacement = owner.acquire<T>(next);
            deactivate();
            manager = owner.lifetime;
            entry = std::move(replacement);
        }

        ResourceID identity; ///< Serializable path, independent of cache state.
        std::weak_ptr<ResourceManager::Lifetime> manager; ///< Expired after shutdown or while inactive.
        std::shared_ptr<T> entry; ///< Retained while active and nonempty.
    };

    /** @addtogroup resources
     *  @{
     */
    /**
     * @brief Visit nested stored resource fields, including inherited properties, skipping getter snapshots.
     * @tparam Visitor Callable accepting a reflected resource field.
     * @param root Borrowed object or configuration. Its constness propagates to every field.
     * @param visit Synchronous callback. Do not change the structure while walking it.
     */
    template<class Visitor>
    void visitResources(const Reflection::Value& root, const Visitor& visit)
    {
        if (root.get<ResourceReference>())
            visit(root);
        else if (root)
            for (const auto& field : root.type()->properties())
                if (field.isMember())
                    visitResources(field.read(root), visit);
    }

    /**
     * @brief Bind writable resource members before publishing a newly constructed object.
     * @param root Mutable reflected object. Read-only properties retain their owner's lifecycle.
     * @param manager Shared cache for the entire traversal.
     */
    inline void activateResources(const Reflection::Value& root, ResourceManager& manager = resources())
    {
        visitResources(root, [&](const Reflection::Value& field) {
            if (auto* resource = field.edit<ResourceReference>())
                resource->activate(manager);
        });
    }
    /** @} */
}
