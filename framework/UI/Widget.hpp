/**
 * @file
 * @brief Base for UI elements that own and render a tree of children.
 * @ingroup ui
 */
#pragma once

#include "Layout.hpp"
#include "PointerEvent.hpp"
#include <SDL3/SDL.h>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/** @defgroup ui User interface
 *  @brief Widget ownership, layout and rendering.
 */

/**
 * @brief Retained widgets with parent-relative coordinates.
 * @ingroup ui
 */
namespace UI
{
    /**
     * @brief Canvas layers in back-to-front order. Inherit resolves to the
     * nearest explicit ancestor layer, defaulting to Medium at the root.
     * @ingroup ui
     */
    enum class Strata { Background, Low, Medium, High, Tooltip, Inherit };

    /**
     * @brief Controls pointer targeting independently of drawing and opacity.
     * @ingroup ui
     */
    enum class HitTestMode
    {
        Enabled,      ///< Test this widget and allow its descendants.
        ChildrenOnly, ///< Skip this widget but allow its descendants.
        Disabled      ///< Skip this entire branch, even across strata.
    };

    /**
     * @brief Base for UI elements that own and render a tree of children.
     * @ingroup ui
     */
    class Widget
    {
    public:
        /// Only a canvas may attach widget types that require a root position.
        static constexpr bool canvasOnly = false;

        /// Destroy the widget and its owned descendants.
        virtual ~Widget() = default;

        /**
         * @brief Retire this canvas branch now and release it at EndFrame.
         * @return True for a new request. Protected, detached and pending widgets return false.
         * @warning Current dispatch can finish. Discard borrowed pointers before the sweep.
         */
        bool destroy()
        {
            if (!allowDirectDestruction || isPendingDestruction() || !requestSweep())
                return false;
            pendingDestruction = true;
            invalidateDrawOrder();
            return true;
        }

        /// @return True if this widget or an owning ancestor is awaiting destruction.
        bool isPendingDestruction() const
        {
            return pendingDestruction || (parent && parent->isPendingDestruction());
        }

        /// Requested offset and fixed dimensions. Dynamic axes ignore the corresponding dimension.
        SDL_FRect bounds;

        /// Child anchor and parent alignment. Changes take effect on the next layout.
        Placement placement;

        /// Independent width and height policies, applied at the next measurement.
        Sizing sizing;

        /**
         * @brief Include this child when its parent measures content.
         * False also removes it from container stacking and gaps. It keeps free
         * placement, ownership, drawing and hit testing, which suits overlays.
         */
        bool affectsParentSize;

        /// Optional diagnostic name. Names need not be unique.
        std::string name;

        /**
         * @brief Connect application listeners here. Keep each returned Connection alive.
         * @return This widget's signals, allocated on first use.
         * @code
         * press = panel.pointer().down.connect(this, &Editor::handlePress);
         * @endcode
         * @see onPointerDown
         */
        PointerEvents& pointer()
        {
            if (!pointerListeners)
                pointerListeners = std::make_unique<PointerEvents>();
            return *pointerListeners;
        }

        /**
         * @brief Describe a target using its named ancestors in tree order.
         * @return A path ending in the widget name or "(unnamed)".
         */
        std::string debugPath() const
        {
            std::string path;
            appendNames(path);
            if (name.empty())
                path += path.empty() ? "(unnamed)" : " > (unnamed)";
            return path;
        }

        /// @return Local targeting mode before ancestor restrictions.
        HitTestMode hitTestMode() const { return mode; }

        /// @return True while this widget or a descendant is the physical hit.
        bool isHovered() const { return hovered; }
        /// @return True while this widget owns movement and a pending release.
        bool hasPointerCapture() const { return captured; }

        /**
         * @brief Change pointer targeting without changing visibility.
         * @param value Local mode. A disabled ancestor takes precedence.
         */
        void setHitTestMode(HitTestMode value)
        {
            if (mode == value)
                return;
            mode = value;
            invalidateDrawOrder();
        }

        /// @return The assigned layer, including Strata::Inherit.
        Strata strata() const { return assignedStrata; }

        /// @return The resolved layer used for drawing on the canvas.
        Strata effectiveStrata() const
        {
            if (assignedStrata != Strata::Inherit)
                return assignedStrata;
            return parent ? parent->effectiveStrata() : Strata::Medium;
        }

        /**
         * @brief Override the parent layer in either direction.
         * @param layer New layer, or Strata::Inherit to follow the parent again.
         */
        void setStrata(Strata layer)
        {
            if (assignedStrata == layer)
                return;
            assignedStrata = layer;
            invalidateDrawOrder();
        }

        /**
         * @brief Append a child in sibling order. Create windows with Canvas::create().
         * @tparam T Widget subclass constructible from its nested Options type.
         * @param options Initial configuration passed to the child.
         * @return A borrowed reference to the child owned by this widget.
         * @warning Destruction of the child or an owning ancestor invalidates the reference.
         *
         * @code
         * UI::Panel parent({.bounds = {20, 20, 200, 100}});
         * auto& child = parent.createChild<UI::Panel>({.bounds = {8, 8, 60, 40}});
         * child.background = {80, 160, 220, 255};
         * @endcode
         */
        template<typename T>
        T& createChild(typename T::Options options)
        {
            static_assert(!T::canvasOnly, "Use Canvas::create() for top-level windows.");
            return attach(std::make_unique<T>(options));
        }

        /// @return Last measured size before any parent allocation, initially zero.
        Size desiredSize() const { return resolved.desired; }

        /// @return Last arranged rectangle relative to the parent, initially zero.
        SDL_FRect localBounds() const { return resolved.local; }

        /**
         * @brief Read the cached rectangle without walking ancestors.
         * @return Last arranged canvas coordinates excluding Canvas::origin, initially zero.
         * @see Canvas::layout
         */
        SDL_FRect canvasBounds() const { return resolved.canvas; }

        /**
         * @brief Render a standalone subtree in creation order. Canvas::render() applies strata.
         * @param renderer Borrowed SDL renderer for the current frame.
         * @param origin Canvas origin in renderer coordinates, shared by the whole tree.
         */
        void render(SDL_Renderer* renderer, SDL_FPoint origin = {})
        {
            if (isPendingDestruction())
                return;
            // Include ancestor layout when rendering just one attached branch.
            Widget* top = this;
            while (top->parent)
                top = top->parent;
            top->layoutTree();
            drawTree(renderer, origin);
        }

    protected:
        /**
         * @brief Override for a widget's own press behaviour, before pointer().down.
         * @param event Direct hit only. Use pointer().down.connect() for application code.
         */
        virtual void onPointerDown(PointerEvent& event) { (void)event; }

        /**
         * @brief Handle a release, possibly outside the widget during capture.
         * @param event Borrowed input delivered before pointer().up listeners.
         */
        virtual void onPointerUp(PointerEvent& event) { (void)event; }

        /**
         * @brief Handle pointer motion directed to this widget.
         * @param event Borrowed input delivered before pointer().move listeners.
         */
        virtual void onPointerMove(PointerEvent& event) { (void)event; }

        /**
         * @brief Respond after this widget joins the hover path. Target only.
         * @param event Borrowed input delivered before pointer().enter listeners.
         */
        virtual void onPointerEnter(PointerEvent& event) { (void)event; }

        /**
         * @brief Respond after this widget leaves the hover path. Target only.
         * @param event Borrowed input delivered before pointer().leave listeners.
         */
        virtual void onPointerLeave(PointerEvent& event) { (void)event; }

        /**
         * @brief Clear interaction state after interrupted capture. Target only.
         * @param event Borrowed input delivered before pointer().cancel listeners.
         */
        virtual void onPointerCancel(PointerEvent& event) { (void)event; }

        /**
         * @brief Override to intercept descendant input before pointer().capture.
         * @param event Travelling from the top-level ancestor toward the target.
         */
        virtual void onPointerEventCapture(PointerEvent& event) { (void)event; }

        /**
         * @brief Override to handle descendant input before pointer().bubble.
         * @param event Returning from the target toward the top-level ancestor.
         */
        virtual void onPointerEventBubble(PointerEvent& event) { (void)event; }

        /**
         * @brief Initialise a widget's local rectangle.
         * @param bounds Initial offsets and dimensions in canvas units.
         * @param name Optional diagnostic name copied at construction.
         * @param mode Initial pointer targeting mode.
         * @param allowDirectDestruction False protects children required by their owner.
         * @param placement Child anchor and parent alignment, defaulting to the parent's policy.
         * @param sizing Initial size policies and limits.
         * @param affectsParentSize Include this widget in parent measurement and container flow.
         */
        explicit Widget(SDL_FRect bounds, std::string_view name = {},
                        HitTestMode mode = HitTestMode::Enabled, bool allowDirectDestruction = true,
                        Placement placement = {}, Sizing sizing = {}, bool affectsParentSize = true)
            : bounds(bounds), placement(placement), sizing(sizing), affectsParentSize(affectsParentSize),
              name(name), mode(mode),
              allowDirectDestruction(allowDirectDestruction) {}

        /**
         * @brief Override to provide a custom hit shape.
         * @param point Position relative to the canvas origin.
         * @return True inside the hit shape, which defaults to the layout rectangle.
         */
        virtual bool containsPoint(SDL_FPoint point) const
        {
            const auto area = canvasBounds();
            return SDL_PointInRectFloat(&point, &area);
        }

        /**
         * @brief Access direct children for layout.
         * @return A borrowed collection whose widgets can be repositioned by the derived class.
         */
        const auto& childWidgets() const { return children; }

        /**
         * @brief Measure natural content after all live children have been measured.
         * @return Largest required extent on each dynamic axis, zero for empty content.
         * @note Called only when sizing needs content. Fixed axes and limits are
         * applied by measureTree(). Read child desiredSize(), never old arrangements.
         */
        virtual Size measure() const
        {
            Size result;
            for (const auto& child : children)
            {
                if (child->pendingDestruction || !child->affectsParentSize)
                    continue;
                const Size needed = measureChild(*child);
                result.width = std::max(result.width, needed.width);
                result.height = std::max(result.height, needed.height);
            }
            return result;
        }

        /**
         * @brief Calculate a child's space requirement using its current measured size.
         * @param child Participating direct child.
         * @param fallback Default point shared with arrangement.
         * @param stack Optional container axis. Slots on that axis ignore placement.
         * @return Required free extents on dynamic axes and child size on stacked or fixed axes.
         */
        Size measureChild(const Widget& child, Point fallback = Point::TopLeft,
                          std::optional<Direction> stack = {}) const
        {
            Size size = child.desiredSize();
            // A zero-sized reference isolates the anchor and signed offset from parent size.
            const auto zero = child.placement.resolve({}, size, {child.bounds.x, child.bounds.y}, fallback);
            const auto factors = pointFactors(child.placement.alignment.value_or(inside(fallback)).point);
            if (sizing.width == SizeMode::Dynamic && stack != Direction::Horizontal)
                size.width = child.fitExtent(zero.x, size.width, factors.x, true);
            if (sizing.height == SizeMode::Dynamic && stack != Direction::Vertical)
                size.height = child.fitExtent(zero.y, size.height, factors.y, false);
            return size;
        }

        /**
         * @brief Override to allocate direct children after this widget's own position resolves.
         * Each child starts with its placement resolved against this widget's local size. Use
         * arrangeChild() for custom slots. Descendants are arranged after this returns.
         */
        virtual void arrangeChildren() {}

        /**
         * @brief Assign a child rectangle for this pass without changing its request.
         * @param child Direct child of this widget.
         * @param area Rectangle relative to this widget's top-left corner.
         * @pre Call only from arrangeChildren().
         */
        void arrangeChild(Widget& child, SDL_FRect area)
        {
            if (child.parent == this)
                child.resolved.local = area;
        }

        /**
         * @brief Draw this widget's own visuals.
         * @param renderer Borrowed SDL renderer for the current frame.
         * @param area Rectangle in renderer coordinates, including the canvas origin.
         */
        virtual void draw(SDL_Renderer* renderer, const SDL_FRect& area) const = 0;

    private:
        friend class Canvas;
        friend class PointerEvent;

        /// @return Whether a left press anywhere in this top-level branch should raise it.
        virtual bool raisesOnPress() const { return false; }

        /**
         * @brief Run this phase's virtual handler before its registered listeners.
         * @param event Borrowed event prepared by Canvas for this widget and phase.
         * @note Immediate cancellation stops listeners here. Canvas checks ordinary
         * propagation cancellation after this widget finishes.
         * @see pointer()
         */
        void dispatchPointerEvent(PointerEvent& event)
        {
            auto keepGoing = [&event] { return !event.immediatePropagationStopped(); };
            // Access the optional listener collection only after the virtual handler.
            auto notify = [&](auto signal) {
                if (pointerListeners)
                    (pointerListeners.get()->*signal).emitWhile(keepGoing, event);
            };
            if (event.phase() == EventPhase::Capture)
            {
                onPointerEventCapture(event);
                return notify(&PointerEvents::capture);
            }
            if (event.phase() == EventPhase::Bubble)
            {
                onPointerEventBubble(event);
                return notify(&PointerEvents::bubble);
            }
            switch (event.type)
            {
                case PointerEventType::Down:
                    onPointerDown(event);
                    return notify(&PointerEvents::down);
                case PointerEventType::Up:
                    onPointerUp(event);
                    return notify(&PointerEvents::up);
                case PointerEventType::Move:
                    onPointerMove(event);
                    return notify(&PointerEvents::move);
                case PointerEventType::Enter:
                    onPointerEnter(event);
                    return notify(&PointerEvents::enter);
                case PointerEventType::Leave:
                    onPointerLeave(event);
                    return notify(&PointerEvents::leave);
                case PointerEventType::Cancel:
                    onPointerCancel(event);
                    return notify(&PointerEvents::cancel);
            }
        }

        /**
         * @brief Append non-empty names from the root down to this widget.
         * @param[in,out] path Diagnostic path accumulated by debugPath().
         */
        void appendNames(std::string& path) const
        {
            if (parent)
                parent->appendNames(path);
            if (name.empty())
                return;
            if (!path.empty())
                path += " > ";
            path += name;
        }

        /**
         * @brief Adopt a fully constructed widget and invalidate the canvas lists.
         * @tparam T Concrete widget type.
         * @param child Non-null widget whose ownership transfers to this parent.
         * @return Borrowed reference valid until this branch is destroyed.
         */
        template<typename T>
        T& attach(std::unique_ptr<T> child)
        {
            child->parent = this;
            T& reference = *child;
            children.push_back(std::move(child));
            invalidateDrawOrder();
            return reference;
        }

        /**
         * @brief Forward a draw or hit order change to the canvas root.
         * Detached subtrees have no canvas to notify until their parent attaches.
         */
        virtual void invalidateDrawOrder()
        {
            if (parent)
                parent->invalidateDrawOrder();
        }

        /**
         * @brief Ask the owning canvas to schedule an EndFrame sweep.
         * @return True if a sweep covers the request, false for a detached tree.
         */
        virtual bool requestSweep()
        {
            return parent && parent->requestSweep();
        }

        /**
         * @brief Remove marked children before visiting the surviving branches.
         * @pre Canvas has finished dispatch and cleared references to retired widgets.
         * @warning Erasing an owner invalidates borrowed references to its entire subtree.
         * @see destroy()
         */
        void sweepDestroyedChildren()
        {
            // Erasing an owning pointer also destroys all children beneath it.
            std::erase_if(children, [](const auto& child) { return child->pendingDestruction; });
            for (auto& child : children)
                child->sweepDestroyedChildren();
        }

        /// Measure the complete tree before assigning the root's rectangle and descending.
        void layoutTree()
        {
            measureTree();
            resolved.local = {bounds.x, bounds.y, resolved.desired.width, resolved.desired.height};
            arrangeTree({});
        }

        /**
         * @brief Resolve one child's contribution on an axis and diagnose impossible placement.
         * @param start Near edge relative to the parent alignment point.
         * @param extent Measured child dimension.
         * @param factor Normalised parent alignment on this axis.
         * @param horizontal True for width, false for height.
         * @return Required extent or zero to preserve placement without a feedback loop.
         */
        float fitExtent(float start, float extent, float factor, bool horizontal) const
        {
            const auto needed = requiredExtent(start, extent, factor);
#ifndef NDEBUG
            bool& warned = horizontal ? warnedWidth : warnedHeight;
            if (!needed && !warned)
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                            "Layout: %s cannot fit its parent's dynamic %s. Ignoring this axis. "
                            "For an overlay set affectsParentSize = false.", debugPath().c_str(),
                            horizontal ? "width" : "height");
            warned = !needed;
#else
            (void)horizontal;
#endif
            return needed.value_or(0);
        }

        /// Constrain each child's size before measuring its parent. Fixed widgets skip content measurement.
        void measureTree()
        {
            if (pendingDestruction)
                return;
            for (const auto& child : children)
                child->measureTree();
            resolved.desired = sizing.resolve(bounds, sizing.needsContent() ? measure() : Size{});
        }

        /**
         * @brief Translate the allocated rectangle and resolve child slots before descending.
         * @param parentPosition Parent's top-left corner in canvas coordinates.
         */
        void arrangeTree(SDL_FPoint parentPosition)
        {
            if (pendingDestruction)
                return;
            resolved.canvas = resolved.local;
            resolved.canvas.x += parentPosition.x;
            resolved.canvas.y += parentPosition.y;

            for (const auto& child : children)
            {
                if (child->pendingDestruction)
                    continue;
                child->resolved.local = child->placement.resolve(
                    {resolved.local.w, resolved.local.h}, child->desiredSize(),
                    {child->bounds.x, child->bounds.y});
            }
            arrangeChildren();
            for (const auto& child : children)
                child->arrangeTree({resolved.canvas.x, resolved.canvas.y});
        }

        /**
         * @brief Draw a standalone branch using one completed layout for the whole tree.
         * @param renderer Borrowed renderer for this pass.
         * @param origin Offset from canvas to renderer coordinates.
         */
        void drawTree(SDL_Renderer* renderer, SDL_FPoint origin) const
        {
            if (pendingDestruction)
                return;
            drawAt(renderer, origin);
            for (const auto& child : children)
                child->drawTree(renderer, origin);
        }

        /**
         * @brief Draw only this widget at its resolved position after layout.
         * @param renderer Borrowed renderer for the current pass.
         * @param origin Canvas origin in renderer coordinates.
         */
        void drawAt(SDL_Renderer* renderer, SDL_FPoint origin) const
        {
            SDL_FRect area = canvasBounds();
            area.x += origin.x;
            area.y += origin.y;
            draw(renderer, area);
        }

        LayoutResult resolved; ///< Last measured size and arranged rectangles, separate from bounds.
#ifndef NDEBUG
        mutable bool warnedWidth = false;  ///< Suppress repeated warnings until width fits again.
        mutable bool warnedHeight = false; ///< Suppress repeated warnings until height fits again.
#endif
        Strata assignedStrata = Strata::Inherit; ///< Local choice before resolving inheritance.
        HitTestMode mode; ///< Local policy before ancestor restrictions.
        const bool allowDirectDestruction; ///< Protects required children from independent removal.
        bool pendingDestruction = false; ///< Direct mark. Ancestor marks also retire this widget.
        bool hovered = false; ///< Updated before enter and leave callbacks.
        bool captured = false; ///< Mirrors this widget's ownership of canvas pointer capture.
        /// Allocated on first pointer() access. Virtual handlers work without this collection.
        std::unique_ptr<PointerEvents> pointerListeners;
        /// Borrowed owning parent, null for a standalone widget or canvas root.
        Widget* parent = nullptr;
        /// Exclusively owned children in sibling order. Moving a pointer preserves its widget's address.
        std::vector<std::unique_ptr<Widget>> children;
    };

    inline bool PointerEvent::capturePointer()
    {
        if (type != PointerEventType::Down || stage != EventPhase::Target)
            return false;
        if (capture.owner)
            return capture.owner == current && capture.button == button;
        capture = {current, button};
        current->captured = true;
        return true;
    }

    inline void PointerEvent::releasePointer()
    {
        if (capture.owner == current)
        {
            current->captured = false;
            capture = {};
        }
    }
}
 
