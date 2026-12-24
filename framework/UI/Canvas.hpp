/**
 * @file
 * @brief Independent 2D widget trees with their own drawing origins.
 * @ingroup ui
 */
#pragma once

#include "Widget.hpp"
#include "../Scheduling/Scheduler.hpp"
#include <algorithm>
#include <array>
#include <ranges>

namespace UI
{
    /**
     * @brief Owns a widget tree and places it on the current render target.
     * @ingroup ui
     *
     * Each canvas has an invisible root at local (0, 0). Moving the canvas
     * changes where the tree draws while preserving widget coordinates.
     *
     * @code
     * UI::Canvas canvas;
     * canvas.origin = {20, 20};
     * auto& panel = canvas.create<UI::Panel>({.bounds = {10, 5, 100, 50}});
     * canvas.render(renderer); // Panel draws at (30, 25).
     * @endcode
     */
    class Canvas
    {
    public:
        /// Register coalesced tasks for draw order and end-of-frame destruction.
        Canvas()
            : root(*this),
              rebuildTask(Scheduling::registerTask(
                  {"Canvas draw order", Scheduling::Phase::PreRender},
                  this, &Canvas::ensureDrawOrder)),
              destructionTask(Scheduling::registerTask(
                  {"Canvas destruction", Scheduling::Phase::EndFrame},
                  this, &Canvas::processDestruction)) {}

        // The root and scheduler both refer to this canvas by address.
        Canvas(const Canvas&) = delete;
        Canvas& operator=(const Canvas&) = delete;

        /// Renderer position corresponding to canvas coordinates (0, 0).
        SDL_FPoint origin = {};

        /**
         * @brief Add a top-level widget to this canvas in drawing order.
         * @tparam T Widget subclass with an Options type.
         * @param options Initial settings with bounds relative to the canvas origin.
         * @return A borrowed reference valid until the widget is swept or the canvas is destroyed.
         */
        template<typename T>
        T& create(typename T::Options options)
        {
            // Construct here so Canvas can call Window's protected constructor.
            return root.attach(std::unique_ptr<T>(new T(options)));
        }

        /**
         * @brief Move a root branch ahead of its siblings within each layer.
         * @param widget Direct child of this canvas.
         * @return True if the order changed.
         */
        bool bringToFront(Widget& widget)
        {
            return reorder(widget, true);
        }

        /**
         * @brief Move a root branch behind its siblings within each layer.
         * @param widget Direct child of this canvas.
         * @return True if the order changed.
         */
        bool sendToBack(Widget& widget)
        {
            return reorder(widget, false);
        }

        /**
         * @brief Find the frontmost eligible widget without dispatching events.
         * @param position Point in renderer coordinates, including the canvas origin.
         * @return Borrowed target or nullptr on a miss. Valid until the widget is destroyed.
         * @code
         * if (auto* target = canvas.hitTest({50, 60}))
         *     SDL_Log("Hit: %s", target->debugPath().c_str());
         * @endcode
         */
        Widget* hitTest(SDL_FPoint position)
        {
            // Input can arrive before the first render or after public bounds change.
            root.layoutTree();
            ensureDrawOrder();
            position.x -= origin.x;
            position.y -= origin.y;
            for (const auto& layer : std::views::reverse(hitLayers))
                for (Widget* widget : std::views::reverse(layer))
                    if (widget->containsPoint(position))
                        return widget;
            return nullptr;
        }

        /**
         * @brief Route a press through ancestors, its target and back through ancestors.
         * @param position Renderer coordinates, including the canvas origin.
         * @param button SDL button number.
         * @param clicks Consecutive click count supplied by SDL.
         * @return Borrowed original target, or nullptr when nothing was hit.
         * @warning Keep the canvas and route widgets alive until dispatch returns.
         */
        Widget* pointerDown(SDL_FPoint position, Uint8 button, Uint8 clicks = 1)
        {
            updateHover(position);
            return route(PointerEventType::Down, hoveredTarget, button, clicks);
        }

        /**
         * @brief Update physical hover and route motion through the capture owner or hit.
         * @param position Renderer coordinates.
         */
        void pointerMove(SDL_FPoint position)
        {
            updateHover(position);
            route(PointerEventType::Move, capture.owner ? capture.owner : hoveredTarget);
        }

        /**
         * @brief Deliver a release and end capture for the matching button.
         * @param position Renderer coordinates.
         * @param button SDL button number.
         * @param clicks Consecutive click count supplied by SDL.
         */
        void pointerUp(SDL_FPoint position, Uint8 button, Uint8 clicks = 1)
        {
            updateHover(position);
            const bool matching = capture.owner && capture.button == button;
            route(PointerEventType::Up, matching ? capture.owner : hoveredTarget, button, clicks);
        }

        /// Clear physical hover on window exit. A drag can still receive its release.
        void pointerLeave()
        {
            pointerPresent = false;
            changeHover(nullptr);
        }

        /// Clear hover and cancel any captured interaction on focus loss.
        void cancelPointer()
        {
            pointerLeave();
            cancelCapture();
        }

        /**
         * @brief Lay out and draw the tree, refreshing hover even without mouse motion.
         * @param renderer Borrowed SDL renderer shared with any label text engines.
         */
        void render(SDL_Renderer* renderer)
        {
            if (pointerPresent)
                updateHover(lastPosition);
            else
                root.layoutTree();
            // Hover listeners may have reordered the tree.
            ensureDrawOrder();
            for (const auto& layer : layers)
                for (const Widget* widget : layer)
                    widget->drawAt(renderer, origin);
        }

    private:
        SDL_FPoint localPointer() const
        {
            return {lastPosition.x - origin.x, lastPosition.y - origin.y};
        }

        void updateHover(SDL_FPoint position)
        {
            pointerPresent = true;
            lastPosition = position;
            Widget* hit = hitTest(position);
            if (capture.owner)
            {
                // Disabling a branch mid-drag must not strand a pressed widget.
                for (auto* w = capture.owner; w != &root; w = w->parent)
                {
                    if (w->pendingDestruction || w->mode == HitTestMode::Disabled ||
                        (w == capture.owner && w->mode != HitTestMode::Enabled))
                    {
                        cancelCapture();
                        break;
                    }
                }
            }
            changeHover(hit);
        }

        void changeHover(Widget* hit)
        {
            if (hit == hoveredTarget)
                return;

            // The first already-hovered ancestor is shared by the old and new paths.
            std::vector<Widget*> entering;
            Widget* shared = hit;
            while (shared && shared != &root && !shared->hovered)
            {
                entering.push_back(shared);
                shared = shared->parent;
            }
            for (auto* w = hoveredTarget; w && w != &root && w != shared; w = w->parent)
            {
                w->hovered = false;
                notifyDirect(PointerEventType::Leave, w);
            }
            // Leave or cancel callbacks may have retired the proposed target.
            hoveredTarget = hit;
            for (auto* w : std::views::reverse(entering))
            {
                if (w->isPendingDestruction())
                    break;
                w->hovered = true;
                notifyDirect(PointerEventType::Enter, w);
            }
        }

        void cancelCapture()
        {
            if (!capture.owner)
                return;
            const auto previous = capture;
            previous.owner->captured = false;
            capture = {};
            notifyDirect(PointerEventType::Cancel, previous.owner, previous.button);
        }

        void notifyDirect(PointerEventType type, Widget* widget, Uint8 button = 0)
        {
            PointerEvent event(capture, type, widget, localPointer(), button, 0);
            visit(event, widget, EventPhase::Target);
        }

        bool visit(PointerEvent& event, Widget* widget, EventPhase phase)
        {
            const auto area = widget->canvasBounds();
            event.current = widget;
            event.stage = phase;
            event.local = {event.position.x - area.x, event.position.y - area.y};
            widget->dispatchPointerEvent(event);
            return !event.propagationStopped();
        }

        Widget* route(PointerEventType type, Widget* target, Uint8 button = 0, Uint8 clicks = 0)
        {
            // Check once so an active route still finishes after a destroy() request.
            if (!target || target->isPendingDestruction())
                return nullptr;

            std::vector<Widget*> ancestors;
            for (auto* parent = target->parent; parent != &root; parent = parent->parent)
                ancestors.push_back(parent);

            PointerEvent event(capture, type, target, localPointer(), button, clicks);
            const bool releasing = type == PointerEventType::Up && capture.owner == target &&
                                   button == capture.button;
            for (auto* widget : std::views::reverse(ancestors))
            {
                if (!visit(event, widget, EventPhase::Capture))
                {
                    // An intercepted release cannot leave the target pressed.
                    if (releasing)
                        cancelCapture();
                    return target;
                }
            }

            visit(event, target, EventPhase::Target);
            if (releasing)
                event.releasePointer();
            if (!event.propagationStopped())
                for (auto* widget : ancestors)
                    if (!visit(event, widget, EventPhase::Bubble))
                        break;
            return target;
        }

        // Reuse Widget's child ownership and traversal without drawing a background.
        class Root : public Widget
        {
        public:
            explicit Root(Canvas& owner) : Widget({0, 0, 0, 0}), owner(owner) {}

        private:
            void draw(SDL_Renderer*, const SDL_FRect&) const override {}
            void invalidateDrawOrder() override { owner.invalidateDrawOrder(); }
            bool requestSweep() override
            {
                owner.destructionTask.request();
                return true; // An already queued task covers this request too.
            }
            Canvas& owner;
        };

        void processDestruction()
        {
            // Cleanup callbacks can retire another branch. Resolve both borrowed
            // pointers before releasing any ownership, even without a render pass.
            while (true)
            {
                if (capture.owner && capture.owner->isPendingDestruction())
                    cancelCapture();
                else if (hoveredTarget && hoveredTarget->isPendingDestruction())
                    changeHover(nullptr);
                else
                    break;
            }

            ensureDrawOrder();
            root.sweepDestroyedChildren();
        }

        bool reorder(Widget& widget, bool toFront)
        {
            auto& roots = root.children;
            auto it = std::find_if(roots.begin(), roots.end(),
                [&](const auto& child) { return child.get() == &widget; });
            if (it == roots.end() || (toFront ? it + 1 == roots.end() : it == roots.begin()))
                return false;

            // Rotate owning pointers, preserving widget addresses and other siblings' order.
            if (toFront)
                std::rotate(it, it + 1, roots.end());
            else
                std::rotate(roots.begin(), it, it + 1);
            invalidateDrawOrder();
            return true;
        }

        void invalidateDrawOrder()
        {
            dirty = true;
            rebuildTask.request();
        }

        // Also covers changes made after PreRender or rendering outside the frame loop.
        void ensureDrawOrder()
        {
            if (!dirty)
                return;

            for (auto& layer : layers)
                layer.clear();
            for (auto& layer : hitLayers)
                layer.clear();
            collectChildren(root, Strata::Medium, true);
            dirty = false;
        }

        void collectChildren(const Widget& parent, Strata inherited, bool allowHits)
        {
            for (const auto& child : parent.children)
            {
                if (child->pendingDestruction)
                    continue;
                const Strata layer = child->strata() == Strata::Inherit ? inherited : child->strata();
                const auto index = static_cast<std::size_t>(layer);
                layers[index].push_back(child.get());

                const auto mode = child->hitTestMode();
                if (allowHits && mode == HitTestMode::Enabled)
                    hitLayers[index].push_back(child.get());
                // Disabled branches still draw, including children on other layers.
                collectChildren(*child, layer, allowHits && mode != HitTestMode::Disabled);
            }
        }

        // Inherit is the final enum value and never needs a drawing bucket.
        static constexpr auto layerCount = static_cast<std::size_t>(Strata::Inherit);
        Root root;
        SDL_FPoint lastPosition = {};
        bool pointerPresent = false;
        Widget* hoveredTarget = nullptr;
        Internal::PointerCapture capture;
        std::array<std::vector<Widget*>, layerCount> layers;
        std::array<std::vector<Widget*>, layerCount> hitLayers;
        bool dirty = false;
        Scheduling::TaskRegistration rebuildTask;
        Scheduling::TaskRegistration destructionTask;
    };
}
