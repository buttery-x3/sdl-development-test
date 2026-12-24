/**
 * @file
 * @brief Base for UI elements that own and render a tree of children.
 * @ingroup ui
 */
#pragma once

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

        /// Position relative to the parent and size in canvas units.
        SDL_FRect bounds;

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
         * @warning Destroying an owning ancestor invalidates the reference.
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

        /**
         * @brief Accumulate ancestor offsets using the current layout.
         * @return Rectangle relative to the canvas origin, before placement on the render target.
         */
        SDL_FRect canvasBounds() const
        {
            SDL_FRect result = bounds;
            if (parent)
            {
                const SDL_FRect parentBounds = parent->canvasBounds();
                result.x += parentBounds.x;
                result.y += parentBounds.y;
            }
            return result;
        }

        /**
         * @brief Render a standalone subtree in creation order. Canvas::render() applies strata.
         * @param renderer Borrowed SDL renderer for the current frame.
         * @param origin Canvas origin in renderer coordinates, shared by the whole tree.
         */
        void render(SDL_Renderer* renderer, SDL_FPoint origin = {})
        {
            layoutChildren();
            drawAt(renderer, origin);
            for (const auto& child : children)
                child->render(renderer, origin);
        }

    protected:
        /**
         * @brief Override for a widget's own press behaviour, before pointer().down.
         * @param event Direct hit only. Use pointer().down.connect() for application code.
         */
        virtual void onPointerDown(PointerEvent& event) { (void)event; }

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
         * @param bounds Initial position and dimensions in renderer units.
         * @param name Optional diagnostic name copied at construction.
         * @param mode Initial pointer targeting mode.
         */
        explicit Widget(SDL_FRect bounds, std::string_view name = {},
                        HitTestMode mode = HitTestMode::Enabled)
            : bounds(bounds), name(name), mode(mode) {}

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

        /// Override to position direct children before drawing. The default preserves their positions.
        virtual void layoutChildren() {}

        /**
         * @brief Draw this widget's own visuals.
         * @param renderer Borrowed SDL renderer for the current frame.
         * @param area Rectangle in renderer coordinates, including the canvas origin.
         */
        virtual void draw(SDL_Renderer* renderer, const SDL_FRect& area) const = 0;

    private:
        friend class Canvas;

        void dispatchPointerDown(PointerEvent& event)
        {
            auto keepGoing = [&event] { return !event.immediatePropagationStopped(); };
            switch (event.phase())
            {
                case EventPhase::Capture:
                    onPointerEventCapture(event);
                    if (pointerListeners)
                        pointerListeners->capture.emitWhile(keepGoing, event);
                    break;
                case EventPhase::Target:
                    onPointerDown(event);
                    if (pointerListeners)
                        pointerListeners->down.emitWhile(keepGoing, event);
                    break;
                case EventPhase::Bubble:
                    onPointerEventBubble(event);
                    if (pointerListeners)
                        pointerListeners->bubble.emitWhile(keepGoing, event);
                    break;
            }
        }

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

        template<typename T>
        T& attach(std::unique_ptr<T> child)
        {
            child->parent = this;
            T& reference = *child;
            children.push_back(std::move(child));
            invalidateDrawOrder();
            return reference;
        }

        // A subtree built inside a constructor joins the canvas when its parent attaches.
        virtual void invalidateDrawOrder()
        {
            if (parent)
                parent->invalidateDrawOrder();
        }

        void layoutTree()
        {
            layoutChildren();
            for (const auto& child : children)
                child->layoutTree();
        }

        void drawAt(SDL_Renderer* renderer, SDL_FPoint origin) const
        {
            SDL_FRect area = canvasBounds();
            area.x += origin.x;
            area.y += origin.y;
            draw(renderer, area);
        }

        Strata assignedStrata = Strata::Inherit;
        HitTestMode mode;
        std::unique_ptr<PointerEvents> pointerListeners;
        // The owning parent outlives its children. A root has no parent.
        Widget* parent = nullptr;
        std::vector<std::unique_ptr<Widget>> children;
    };
}
 
