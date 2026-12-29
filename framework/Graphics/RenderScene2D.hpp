/**
 * @file
 * @brief Visual objects and the scene that caches their drawing order.
 * @ingroup graphics
 */
#pragma once

#include "Sprite.hpp"
#include "../World/Object2D.hpp"
#include <algorithm>
#include <variant>
#include <vector>

// Render data borrows live object members. Only changes to ordering or membership require a new list.
namespace Graphics
{
    class RenderScene2D;
    class Renderer2D;

    /**
     * @brief Borrow stable members of the registered object so edits appear without re-sorting.
     * @ingroup graphics
     */
    struct SpriteRenderData
    {
        const Framework::Transform2D* transform; ///< Owner's placement in world units.
        const SpriteAppearance* appearance; ///< Owner's live image settings.
    };

    /**
     * @brief One drawing primitive per visual. Add alternatives as new primitives are introduced.
     * @ingroup graphics
     */
    using RenderData2D = std::variant<SpriteRenderData>;
}

// Visual2D connects a world object to the scene and reports changes to its drawing priority.
namespace Framework
{
    /**
     * @brief Shared drawing and picking settings copied from a creation draft.
     * @ingroup world
     */
    struct VisualOptions
    {
        bool visible = true; ///< Hidden visuals are skipped by drawing and picking.
        bool hitTestable = true; ///< Allow picking while visible.
        int zIndex = 0; ///< Higher values draw later. Equal values keep registration order.

        /// @param type Bind the live visual definitions to editable draft members.
        static void reflect(Reflection::Builder<VisualOptions>& type);
    };

    /**
     * @brief Spatial object that describes one visual representation without drawing it.
     * @ingroup world
     * World2D registers the fully constructed object. Its scene discards borrowed
     * data on retirement and is destroyed before the world's object storage.
     */
    class Visual2D : public Object2D
    {
        friend class Graphics::RenderScene2D;

    public:
        /// Shared drawing visibility for creation options and live visuals.
        inline static const Reflection::PropertyDefinition<bool> visibleProperty{.name = "visible"};
        /// Shared picking eligibility, independent of visibility.
        inline static const Reflection::PropertyDefinition<bool> hitTestableProperty{.name = "hitTestable"};
        /// Signed priority. Options store it directly, while live writes invalidate drawing order.
        inline static const Reflection::PropertyDefinition<int> zIndexProperty{
            .name = "zIndex",
            .metadata = {
                .displayName = "Z-index",
                .description = "Higher values draw in front. Equal values keep registration order.",
                .numeric = {.step = 1}
            }
        };

        bool visible; ///< Checked on every draw. Hiding preserves registration order.
        bool hitTestable; ///< False passes hits through this visual without hiding or reordering it.

        /// @return Signed priority. Higher values draw later.
        int zIndex() const { return depth; }

        /**
         * @brief Request a new drawing order only if the priority changes.
         * @param value New priority. Equal priorities draw in registration order.
         */
        void setZIndex(int value);

        /**
         * @brief Describe Visual2D properties once for inspection.
         * @param type Builder for the cached Visual2D description.
         */
        static void reflect(Reflection::Builder<Visual2D>& type)
        {
            type.name("Visual2D");
            type.base<Object2D>();
            type.property(visibleProperty, &Visual2D::visible);
            type.property(hitTestableProperty, &Visual2D::hitTestable);
            type.property(zIndexProperty, &Visual2D::zIndex, &Visual2D::setZIndex);
        }

        /**
         * @brief Describe this visual during a cache rebuild without mutating the scene.
         * @return Pointers to members whose addresses stay stable until retirement.
         */
        virtual Graphics::RenderData2D renderData() const = 0;

    protected:
        /**
         * @brief Initialise visual properties before registration.
         * @param world Owning two-dimensional world.
         * @param object Common object settings.
         * @param placement World-space transform.
         * @param visual Initial visibility, picking and priority before scene registration.
         */
        Visual2D(World& world, const ObjectOptions& object, const Transform2D& placement, const VisualOptions& visual)
            : Object2D(world, object, placement), visible(visual.visible),
              hitTestable(visual.hitTestable), depth(visual.zIndex) {}

    private:
        /// Invalidate cached member pointers immediately. No destructor calls back into the scene.
        void onRetired() final;

        int depth; ///< Priority controlled by setZIndex().
        Graphics::RenderScene2D* scene = nullptr; ///< Borrowed between registration and retirement.
    };

    inline void VisualOptions::reflect(Reflection::Builder<VisualOptions>& type)
    {
        type.name("VisualOptions");
        type.property(Visual2D::visibleProperty, &VisualOptions::visible);
        type.property(Visual2D::hitTestableProperty, &VisualOptions::hitTestable);
        type.property(Visual2D::zIndexProperty, &VisualOptions::zIndex);
    }
}

// Drawing and picking share this cache. Picking examines the drawing order from front to back.
namespace Graphics
{
    /**
     * @brief Persistent visual registrations and a shared, lazily refreshed drawing order.
     * @ingroup graphics
     * Only World2D registers objects. Creation, retirement and changed Z-index invalidate
     * the cache. PreRender coalesces requests, and an earlier render can rebuild on demand.
     */
    class RenderScene2D
    {
        friend class Framework::World2D;
        friend class Framework::Visual2D;
        friend class Renderer2D;

    public:
        /// Disconnect surviving visuals before the base world starts running object destructors.
        ~RenderScene2D()
        {
            for (const auto& handle : registrations)
                if (auto* visual = handle.get())
                    visual->scene = nullptr;
        }

        /// @return Completed rebuilds for diagnostics, excluding requests that found a clean cache.
        std::size_t rebuildCount() const { return rebuilds; }

        /// The scheduler callback and visual registrations require a stable scene address.
        RenderScene2D(const RenderScene2D&) = delete;
        /// Scenes belong to exactly one world.
        RenderScene2D& operator=(const RenderScene2D&) = delete;

    private:
        /// Cached drawing inputs, discarded before the owner is swept.
        struct Entry
        {
            const Framework::Visual2D* visual; ///< Live visibility and Z-index.
            RenderData2D data; ///< Borrowed transform and appearance.
        };

        /// Register one idle task per scene, cancelled automatically during teardown.
        RenderScene2D()
            : rebuildTask(Scheduling::registerTask({"Scene drawing order", Scheduling::Phase::PreRender},
                                                    this, &RenderScene2D::ensureDrawOrder)) {}

        /**
         * @brief Register a fully constructed visual with a published world identity.
         * @param visual New member of the owning world.
         */
        void attach(Framework::Visual2D& visual)
        {
            registrations.push_back(visual.handle<Framework::Visual2D>());
            visual.scene = this;
            invalidate();
        }

        /// Drop borrowed pointers before EndFrame, even if no renderer consumes this scene.
        void invalidate()
        {
            if (dirty)
                return;
            order.clear();
            dirty = true;
            rebuildTask.request();
        }

        /// Rebuild from live handles in creation order, preserving that order for equal priorities.
        void ensureDrawOrder()
        {
            if (!dirty)
                return;

            std::erase_if(registrations, [](const auto& handle) { return !handle; });
            order.reserve(registrations.size());
            for (const auto& handle : registrations)
            {
                const auto* visual = handle.get();
                order.push_back({visual, visual->renderData()});
            }

            std::stable_sort(order.begin(), order.end(), [](const Entry& a, const Entry& b) {
                return a.visual->zIndex() < b.visual->zIndex();
            });
            dirty = false;
            ++rebuilds;
        }

        std::vector<Framework::ObjectHandle<Framework::Visual2D>> registrations; ///< In creation order, never slot order.
        std::vector<Entry> order; ///< Back to front. Empty whenever the cache is dirty.
        bool dirty = false; ///< A rebuild is needed before consuming the list.
        std::size_t rebuilds = 0; ///< Diagnostic count for this scene's lifetime.
        Scheduling::TaskRegistration rebuildTask; ///< Disconnect before releasing the cached entries.
    };
}

// These callbacks need the complete scene definition to invalidate cached visual entries.
namespace Framework
{
    inline void Visual2D::setZIndex(int value)
    {
        if (depth == value)
            return;
        depth = value;
        if (scene)
            scene->invalidate();
    }

    inline void Visual2D::onRetired()
    {
        if (scene)
            scene->invalidate();
        scene = nullptr;
    }
}
