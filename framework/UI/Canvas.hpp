/**
 * @file
 * @brief Independent 2D widget trees with their own drawing origins.
 * @ingroup ui
 */
#pragma once

#include "Widget.hpp"
#include "../Graphics/Graphics.hpp"
#include "../Scheduling/Scheduler.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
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
     * UI::Canvas canvas(AppTheme::dark());
     * canvas.origin = {20, 20};
     * auto& panel = canvas.create<UI::Panel>({.size = {100, 50}, .position = UI::relative(10, 5)});
     * canvas.render(renderer); // Panel draws at (30, 25).
     * @endcode
     */
    class Canvas
    {
    public:
        /**
         * @brief Establish the root theme and register draw order and destruction tasks.
         * @param selected Required theme. Check valid() before building the tree.
         */
        explicit Canvas(const Theme& selected)
            : root(*this, selected.snapshot()),
              rebuildTask(Scheduling::registerTask(
                  {"Canvas draw order", Scheduling::Phase::PreRender},
                  this, &Canvas::ensureDrawOrder)),
              destructionTask(Scheduling::registerTask(
                  {"Canvas destruction", Scheduling::Phase::EndFrame},
                  this, &Canvas::processDestruction))
        {
            if (!valid())
                SDL_SetError("Canvas theme requires a label font");
        }

        /// @return False if the selected theme lacks a label font. Rendering then does nothing.
        bool valid() const { return theme().valid(); }

        /// @return The theme inherited by top-level widgets unless they select their own.
        const Theme& theme() const { return root.theme(); }

        /// The root and registered tasks require a stable canvas address.
        Canvas(const Canvas&) = delete;
        /// Prevent replacing a canvas while its callbacks refer to it.
        Canvas& operator=(const Canvas&) = delete;

        /// Renderer position corresponding to canvas coordinates (0, 0).
        SDL_FPoint origin = {};

        /**
         * @brief Override the root's dimensions independently of the drawing origin.
         * @param width Horizontal extent in canvas units. Negative values become zero.
         * @param height Vertical extent in canvas units. Negative values become zero.
         * @note The next layout constrains top-level positions to this size. Overflow
         * is clipped at the canvas boundary, including children outside their parent.
         * @see resetSize()
         */
        void setSize(float width, float height)
        {
            sizeOverride = Size{std::max(0.0f, width), std::max(0.0f, height)};
        }

        /// Resume tracking the active render target's logical output size.
        void resetSize() { sizeOverride.reset(); }

        /**
         * @brief Read the explicit dimensions or query SDL's current output size.
         * @param renderer Borrowed renderer, defaulting to the framework renderer.
         * @return Canvas dimensions including SDL logical presentation, or zero when
         * automatic sizing has no available output.
         */
        Size size(SDL_Renderer* renderer = Graphics::renderer()) const
        {
            if (sizeOverride)
                return *sizeOverride;
            if (!renderer)
                return {};

            // The software renderer can report physical pixels even with letterboxing.
            // Prefer the logical dimensions whenever presentation is enabled.
            int width, height;
            SDL_RendererLogicalPresentation mode;
            if (!SDL_GetRenderLogicalPresentation(renderer, &width, &height, &mode))
                return {};
            if (mode == SDL_LOGICAL_PRESENTATION_DISABLED &&
                !SDL_GetCurrentRenderOutputSize(renderer, &width, &height))
                return {};
            return {static_cast<float>(width), static_cast<float>(height)};
        }

        /**
         * @brief Refresh measured sizes and both coordinate caches without drawing.
         * @param renderer Borrowed source for automatic dimensions.
         * @note Rendering and hit testing call this automatically. Call it explicitly
         * to inspect new results immediately after editing widget layout.
         * @code
         * canvas.setSize(400, 300);
         * canvas.layout();
         * const auto area = panel.canvasBounds();
         * canvas.resetSize();
         * @endcode
         */
        void layout(SDL_Renderer* renderer = Graphics::renderer())
        {
            root.size = size(renderer);
            root.layoutTree(origin);
        }

        /**
         * @brief Add a top-level widget to this canvas in drawing order.
         * @tparam T Widget subclass with an Options type.
         * @param options Initial settings with positioning relative to the canvas origin.
         * @return A borrowed reference valid until the widget is swept or the canvas is destroyed.
         */
        template<typename T>
        T& create(typename T::Options options)
        {
            // Construct here so Canvas can call Window's protected constructor.
            return root.attach(std::unique_ptr<T>(new T(root.childTheme(options.theme), options)));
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
         * @return Borrowed target or nullptr on a miss or outside the canvas. Valid until destroyed.
         * @code
         * if (auto* target = canvas.hitTest({50, 60}))
         *     SDL_Log("Hit: %s", target->debugPath().c_str());
         * @endcode
         */
        Widget* hitTest(SDL_FPoint position)
        {
            layout();
            return findHit(position);
        }

        /**
         * @brief Translate one SDL mouse or window event into canvas pointer input.
         * @param event Borrowed event from the framework window. Other event types are ignored.
         * @note Assumes window positions already match renderer coordinates. For custom coordinate
         * mappings, call pointerDown(), pointerMove() and pointerUp() with converted positions.
         * @code
         * void handleEvent(const SDL_Event& event) override
         * {
         *     canvas->handleEvent(event);
         * }
         * @endcode
         */
        void handleEvent(const SDL_Event& event)
        {
            switch (event.type)
            {
                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                    pointerDown({event.button.x, event.button.y}, event.button.button, event.button.clicks);
                    break;
                case SDL_EVENT_MOUSE_MOTION:
                    pointerMove({event.motion.x, event.motion.y});
                    break;
                case SDL_EVENT_MOUSE_BUTTON_UP:
                    pointerUp({event.button.x, event.button.y}, event.button.button, event.button.clicks);
                    break;
                case SDL_EVENT_WINDOW_MOUSE_LEAVE:
                    pointerLeave();
                    break;
                case SDL_EVENT_WINDOW_FOCUS_LOST:
                case SDL_EVENT_WINDOW_HIDDEN:
                    cancelPointer();
                    break;
                case SDL_EVENT_WINDOW_MOUSE_ENTER:
                case SDL_EVENT_WINDOW_FOCUS_GAINED:
                {
                    // Keyboard focus can return while the pointer is still outside.
                    if (event.type == SDL_EVENT_WINDOW_FOCUS_GAINED && SDL_GetMouseFocus() != Graphics::window())
                        break;
                    SDL_FPoint mouse;
                    SDL_GetMouseState(&mouse.x, &mouse.y);
                    pointerMove(mouse);
                    break;
                }
            }
        }

        /**
         * @brief Route a press through ancestors, its target and back through ancestors.
         * A left press raises the hit window within each stratum before handlers run.
         * The original hit still receives the press through the normal route.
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
         * @note Intersect the canvas with the caller's clip and restore it after all strata.
         */
        void render(SDL_Renderer* renderer)
        {
            if (!valid())
                return;
            layout(renderer);
            if (pointerPresent)
            {
                refreshHover();
                // A hover listener can attach or retire children after the hit test.
                if (dirty)
                    layout(renderer);
            }
            ensureDrawOrder();
            SDL_Rect clip = clipBounds();
            if (SDL_RectEmpty(&clip))
                return;

            SDL_Rect previous{};
            const bool clipped = SDL_RenderClipEnabled(renderer);
            if (clipped)
            {
                const SDL_Rect canvas = clip;
                if (!SDL_GetRenderClipRect(renderer, &previous) ||
                    !SDL_GetRectIntersection(&canvas, &previous, &clip))
                    return;
            }
            if (!SDL_SetRenderClipRect(renderer, &clip))
                return;
            for (const auto& layer : layers)
                for (const Widget* widget : layer)
                    widget->drawAt(renderer);
            SDL_SetRenderClipRect(renderer, clipped ? &previous : nullptr);
        }

    private:
        /// @return Canvas bounds in renderer coordinates, rounded inward to whole pixels for drawing and hits.
        SDL_Rect clipBounds() const
        {
            const auto area = root.localBounds();
            const int left = static_cast<int>(std::ceil(origin.x));
            const int top = static_cast<int>(std::ceil(origin.y));
            return {left, top, static_cast<int>(std::floor(origin.x + area.w)) - left,
                               static_cast<int>(std::floor(origin.y + area.h)) - top};
        }

        /**
         * @brief Search the current layout front to back without triggering a second pass.
         * @param position Point in renderer coordinates.
         * @return Borrowed eligible hit, or nullptr when the point misses all widgets.
         * @pre Layout is current for this renderer.
         */
        Widget* findHit(SDL_FPoint position)
        {
            // Captured motion and release bypass hit testing. Hover still ends at the edge.
            const auto clip = clipBounds();
            if (position.x < clip.x || position.y < clip.y ||
                position.x >= clip.x + clip.w || position.y >= clip.y + clip.h)
                return nullptr;
            ensureDrawOrder();
            position.x -= origin.x;
            position.y -= origin.y;
            for (const auto& layer : std::views::reverse(hitLayers))
                for (Widget* widget : std::views::reverse(layer))
                    if (widget->containsPoint(position))
                        return widget;
            return nullptr;
        }

        /// @return Last known pointer position relative to the current canvas origin.
        SDL_FPoint localPointer() const
        {
            return {lastPosition.x - origin.x, lastPosition.y - origin.y};
        }

        /**
         * @brief Record incoming pointer input and refresh layout before routing.
         * @param position Pointer in renderer coordinates, reused on stationary frames.
         */
        void updateHover(SDL_FPoint position)
        {
            pointerPresent = true;
            lastPosition = position;
            layout();
            refreshHover();
        }

        /**
         * @brief Use the latest layout to update hover independently of capture.
         * Cancel ineligible capture before delivering hover transitions. Rendering
         * also calls this when the pointer remains still and widgets move.
         */
        void refreshHover()
        {
            Widget* hit = findHit(lastPosition);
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

        /**
         * @brief Deliver leaves from the old target up and enters down to the new one.
         * @param hit Borrowed physical hit, or nullptr to clear the entire hover path.
         * @note Shared ancestors stay hovered. Each changed widget receives a direct
         * notification after its own flag changes, without capture or bubbling.
         */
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

        /// Clear both capture records before notifying the previous owner of cancellation.
        void cancelCapture()
        {
            if (!capture.owner)
                return;
            const auto previous = capture;
            previous.owner->captured = false;
            capture = {};
            notifyDirect(PointerEventType::Cancel, previous.owner, previous.button);
        }

        /**
         * @brief Send a target-only transition, including cleanup on pending widgets.
         * @param type Enter, Leave or Cancel.
         * @param widget Live recipient borrowed for this call.
         * @param button Captured SDL button on cancellation, otherwise zero.
         */
        void notifyDirect(PointerEventType type, Widget* widget, Uint8 button = 0)
        {
            PointerEvent event(capture, type, widget, localPointer(), button, 0);
            visit(event, widget, EventPhase::Target);
        }

        /**
         * @brief Set the recipient, phase and local coordinates before invoking handlers.
         * @param event Shared event updated for this visit.
         * @param widget Borrowed recipient on the current route.
         * @param phase Handler group to invoke.
         * @return True when propagation may continue to another widget.
         */
        bool visit(PointerEvent& event, Widget* widget, EventPhase phase)
        {
            const auto area = widget->canvasBounds();
            event.current = widget;
            event.stage = phase;
            event.local = {event.position.x - area.x, event.position.y - area.y};
            widget->dispatchPointerEvent(event);
            return !event.propagationStopped();
        }

        /**
         * @brief Dispatch through ancestors, the target and back through ancestors.
         * @param type Down, Move or Up.
         * @param target Physical hit or capture owner, possibly null.
         * @param button SDL button number, or zero for movement.
         * @param clicks Consecutive click count, or zero for movement.
         * @return Borrowed original target, or nullptr if absent or already pending.
         * @note The route survives destroy() requests until dispatch finishes. An
         * intercepted release cancels capture so the owner cannot remain pressed.
         */
        Widget* route(PointerEventType type, Widget* target, Uint8 button = 0, Uint8 clicks = 0)
        {
            // Check once so an active route still finishes after a destroy() request.
            if (!target || target->isPendingDestruction())
                return nullptr;

            std::vector<Widget*> ancestors;
            for (auto* parent = target->parent; parent != &root; parent = parent->parent)
                ancestors.push_back(parent);

            if (type == PointerEventType::Down && button == SDL_BUTTON_LEFT)
            {
                // Reordering moves owning pointers only. The route remains valid.
                auto* branch = ancestors.empty() ? target : ancestors.back();
                if (branch->raisesOnPress())
                    bringToFront(*branch);
            }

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

        /// Invisible owner of top-level widgets and bridge to the canvas scheduler.
        class Root : public Widget
        {
        public:
            /**
             * @brief Anchor the ownership tree at local coordinate zero.
             * @param owner Enclosing canvas that outlives this root.
             * @param selected Snapshot shared by the canvas tree.
             */
            Root(Canvas& owner, ThemeHandle selected) : Widget(std::move(selected), {}), owner(owner) {}

        private:
            /// Adjust only top-level allocations before descendants arrange. Preserve all position requests.
            void arrangeChildren() override
            {
                Widget::arrangeChildren();
                for (const auto& child : childWidgets())
                    if (!child->isPendingDestruction())
                        arrangeChild(*child, constrainToCanvas(child->localBounds(), size));
            }

            /// Supply the required draw hook without producing visible content.
            void draw(SDL_Renderer*, const SDL_FRect&) const override {}
            /// Forward descendant changes to the canvas's coalesced rebuild.
            void invalidateDrawOrder() override { owner.invalidateDrawOrder(); }
            /// @return True whether the EndFrame sweep was newly queued or already pending.
            bool requestSweep() override
            {
                owner.destructionTask.request();
                return true; // An already queued task covers this request too.
            }
            Canvas& owner; ///< Borrowed destination for tree-wide requests.
        };

        /**
         * @brief Sweep retired branches at EndFrame after input dispatch and rendering.
         * Cancel affected capture, clear affected hover and refresh the borrowed
         * draw and hit lists while all widget addresses are still valid.
         * @warning Borrowed references into swept branches expire during this call.
         * @see Widget::destroy()
         */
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

        /**
         * @brief Reposition one top-level branch without changing its strata.
         * @param widget Candidate direct child of the invisible root.
         * @param toFront True to draw last within each layer, false to draw first.
         * @return False for a non-root child or an unchanged order.
         */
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

        /// Mark both lists stale and request one rebuild at the next PreRender phase.
        void invalidateDrawOrder()
        {
            dirty = true;
            rebuildTask.request();
        }

        /**
         * @brief Rebuild stale draw and hit lists in a single tree traversal.
         * Input, rendering and destruction can require current lists before the
         * scheduled PreRender callback runs. A later call with clean lists is cheap.
         */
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

        /**
         * @brief Append live descendants in parent-first sibling order within each layer.
         * @param parent Owner whose children should be visited.
         * @param inherited Resolved layer used when a child inherits its strata.
         * @param allowHits False if an ancestor disabled input for this entire branch.
         * @note Retired branches enter neither list. A layer override cannot undo
         * an ancestor's restriction on input.
         */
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

        /// Number of concrete strata. The final Inherit value has no bucket.
        static constexpr auto layerCount = static_cast<std::size_t>(Strata::Inherit);
        Root root; ///< Owns the entire tree and outlives both task registrations.
        std::optional<Size> sizeOverride; ///< Empty tracks SDL output. Zero is a valid explicit extent.
        SDL_FPoint lastPosition = {}; ///< Renderer coordinates retained for stationary hover.
        bool pointerPresent = false; ///< Whether rendering should refresh hover at lastPosition.
        Widget* hoveredTarget = nullptr; ///< Borrowed physical hit, independent of capture.
        Internal::PointerCapture capture; ///< Borrowed drag owner and initiating mouse button.
        /// Borrowed widgets in back-to-front order, excluding pending branches after a rebuild.
        std::array<std::vector<Widget*>, layerCount> layers;
        /// Eligible subset of layers, searched in reverse for the topmost hit.
        std::array<std::vector<Widget*>, layerCount> hitLayers;
        bool dirty = false; ///< A hierarchy, order or eligibility change invalidated both lists.
        Scheduling::TaskRegistration rebuildTask; ///< Coalesced PreRender refresh.
        Scheduling::TaskRegistration destructionTask; ///< EndFrame sweep shared by all pending branches.
    };
}
