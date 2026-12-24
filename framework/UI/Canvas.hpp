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
        /// Register one coalesced rebuild for both drawing and hit testing.
        Canvas()
            : root(*this),
              rebuildTask(Scheduling::registerTask(
                  {"Canvas draw order", Scheduling::Phase::PreRender},
                  this, &Canvas::ensureDrawOrder)) {}

        // The root and scheduler both refer to this canvas by address.
        Canvas(const Canvas&) = delete;
        Canvas& operator=(const Canvas&) = delete;

        /// Renderer position corresponding to canvas coordinates (0, 0).
        SDL_FPoint origin = {};

        /**
         * @brief Add a top-level widget to this canvas in drawing order.
         * @tparam T Widget subclass with an Options type.
         * @param options Initial settings with bounds relative to the canvas origin.
         * @return A borrowed reference valid for the lifetime of the canvas.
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
            Widget* target = hitTest(position);
            if (!target)
                return nullptr;

            // Snapshot the ownership path once. The invisible root never receives input.
            std::vector<Widget*> ancestors;
            for (auto* parent = target->parent; parent != &root; parent = parent->parent)
                ancestors.push_back(parent);

            position.x -= origin.x;
            position.y -= origin.y;
            PointerEvent event(PointerEventType::Down, target, position, button, clicks);
            auto visit = [&](Widget* widget, EventPhase phase) {
                const auto area = widget->canvasBounds();
                event.current = widget;
                event.stage = phase;
                event.local = {position.x - area.x, position.y - area.y};
                widget->dispatchPointerDown(event);
                return !event.propagationStopped();
            };

            for (auto* widget : std::views::reverse(ancestors))
                if (!visit(widget, EventPhase::Capture))
                    return target;

            if (!visit(target, EventPhase::Target))
                return target;

            for (auto* widget : ancestors)
                if (!visit(widget, EventPhase::Bubble))
                    break;
            return target;
        }

        /**
         * @brief Lay out and draw the entire tree at the current origin.
         * @param renderer Borrowed SDL renderer shared with any label text engines.
         */
        void render(SDL_Renderer* renderer)
        {
            // Layout follows ownership even when a child draws behind its parent.
            root.layoutTree();
            ensureDrawOrder();
            for (const auto& layer : layers)
                for (const Widget* widget : layer)
                    widget->drawAt(renderer, origin);
        }

    private:
        // Reuse Widget's child ownership and traversal without drawing a background.
        class Root : public Widget
        {
        public:
            explicit Root(Canvas& owner) : Widget({0, 0, 0, 0}), owner(owner) {}

        private:
            void draw(SDL_Renderer*, const SDL_FRect&) const override {}
            void invalidateDrawOrder() override { owner.invalidateDrawOrder(); }
            Canvas& owner;
        };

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
        std::array<std::vector<Widget*>, layerCount> layers;
        std::array<std::vector<Widget*>, layerCount> hitLayers;
        bool dirty = false;
        Scheduling::TaskRegistration rebuildTask;
    };
}
