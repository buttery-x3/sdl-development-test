/**
 * @file
 * @brief Independent 2D widget trees with their own drawing origins.
 * @ingroup ui
 */
#pragma once

#include "Widget.hpp"
#include "../Graphics/Graphics.hpp"
#include "../Input/Input.hpp"
#include "../Scheduling/Scheduler.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <ranges>
#include <type_traits>
#include <utility>

// Each canvas owns its widget tree and resolves drawing order, hit testing and focus within that tree.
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
     * UI::Canvas canvas(Editor::Theme::dark());
     * canvas.origin = {20, 20};
     * auto& panel = canvas.create<UI::Panel>({
     *     .layout = {
     *         .size = {.width = UI::Dimension::fixed(100), .height = UI::Dimension::fixed(50)},
     *         .position = UI::Position::manual({.x = 10, .y = 5})
     *     }
     * });
     * canvas.render(renderer); // Panel draws at (30, 25).
     * @endcode
     */
    class Canvas
    {
    public:
        /**
         * @brief Establish the root theme and register draw order and destruction tasks.
         * @param selected Required theme inherited by top-level widgets.
         * @throws std::invalid_argument If the theme lacks a required font.
         */
        explicit Canvas(const Theme& selected)
            : root(*this, {.theme = selected.snapshot()}),
              rebuildTask(Scheduling::registerTask(
                  {"Canvas draw order", Scheduling::Phase::PreRender},
                  this, &Canvas::ensureDrawOrder)),
              destructionTask(Scheduling::registerTask(
                  {"Canvas destruction", Scheduling::Phase::EndFrame},
                  this, &Canvas::processDestruction)) {}

        /// Stop text entry and disconnect the whole tree before any derived widget state is released.
        ~Canvas()
        {
            stopTextEntry();
            root.disconnectRetiringWidgets(true);
        }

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
            const auto extent = size(renderer);
            root.size = {.width = Dimension::fixed(extent.width), .height = Dimension::fixed(extent.height)};
            root.layoutTree(origin);
        }

        /**
         * @brief Add a top-level widget to this canvas in drawing order.
         * @tparam T Widget subclass whose Options contains WidgetOptions widget.
         * @param options Initial settings with positioning relative to the canvas origin.
         * @return A borrowed reference valid until the widget is swept or the canvas is destroyed.
         * @note Theme and constructor exceptions propagate before the new branch joins the canvas.
         */
        template<typename T>
        T& create(typename T::Options options)
        {
            // Construct here so Canvas can call Window's protected constructor.
            return root.attach(std::unique_ptr<T>(new T(root.childContext(options.widget.theme), options)));
        }

        /**
         * @brief Raise a root branch or a hosted window within its own sibling group.
         * @param widget Direct canvas child or window in this canvas. Never raises its host.
         * @return True if the order changed.
         */
        bool bringToFront(Widget& widget)
        {
            return reorder(widget, true);
        }

        /**
         * @brief Lower a root branch or a hosted window within its own sibling group.
         * @param widget Direct canvas child or window in this canvas. Strata still take precedence.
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

        /// @return Logical focus owner, or nullptr once it or its parent retires.
        Widget* focusedWidget() const
        {
            return focused && focused->isVisible() && !focused->isPendingDestruction() ? focused : nullptr;
        }

        /// Release logical focus. Requests during a focus notification are ignored.
        void clearFocus() { changeFocus(nullptr, FocusReason::Programmatic); }

        /**
         * @brief Route pointer samples, focused keys, target-only text and host transitions.
         * @param event Borrowed application input, shared with any widget that consumes it.
         * @note Losing host focus cancels pointer capture but preserves logical focus.
         * Host coordinates currently match renderer coordinates.
         */
        void handleInput(Input::Event& event)
        {
            if (const auto* pointer = event.get<Input::Pointer>())
                routePointer(event, *pointer);
            else if (const auto* key = event.get<Input::Key>())
            {
                if (hostFocused)
                    routeKey(event, *key);
            }
            else if (const auto* text = event.get<Input::Text>())
            {
                auto* target = focusedWidget();
                if (hostFocused && textActive && target && target->acceptsTextInput())
                {
                    TextEvent delivery(event, *text, target);
                    delivery.current = target;
                    target->dispatchTextEvent(delivery);
                }
            }
            else if (const auto* window = event.get<Input::Window>())
            {
                switch (window->action)
                {
                    case Input::WindowAction::PointerLeave:
                        pointerLeave();
                        break;
                    case Input::WindowAction::FocusLost:
                    case Input::WindowAction::Hidden:
                        hostFocused = false;
                        stopTextEntry();
                        cancelPointer();
                        break;
                    case Input::WindowAction::PointerEnter:
                    case Input::WindowAction::FocusGained:
                        if (window->action == Input::WindowAction::FocusGained && !hostFocused)
                        {
                            hostFocused = true;
                            syncTextEntry();
                        }
                        if (window->position)
                            updateHover(*window->position);
                        break;
                }
            }
        }

        /// @return Last known pointer position relative to the current canvas origin.
        SDL_FPoint pointerPosition() const
        {
            return {lastPosition.x - origin.x, lastPosition.y - origin.y};
        }

        /**
         * @brief Inject a press directly into this canvas without affecting global polling.
         * @param position Renderer coordinates, including the canvas origin.
         * @param button SDL button number.
         * @param clicks Consecutive click count.
         * @return Borrowed original target or nullptr on a miss.
         */
        Widget* pointerDown(SDL_FPoint position, Uint8 button, Uint8 clicks = 1)
        {
            Input::Event event(Input::Pointer{Input::PointerAction::Down, position, button, clicks});
            return routePointer(event, *event.get<Input::Pointer>());
        }

        /**
         * @brief Inject movement directly into this canvas through capture or hit testing.
         * @param position Renderer coordinates, including the canvas origin.
         */
        void pointerMove(SDL_FPoint position)
        {
            Input::Event event(Input::Pointer{Input::PointerAction::Move, position});
            handleInput(event);
        }

        /**
         * @brief Inject a release directly into this canvas and end matching capture.
         * @param position Renderer coordinates, including the canvas origin.
         * @param button SDL button number.
         * @param clicks Consecutive click count.
         */
        void pointerUp(SDL_FPoint position, Uint8 button, Uint8 clicks = 1)
        {
            Input::Event event(Input::Pointer{Input::PointerAction::Up, position, button, clicks});
            handleInput(event);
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
        /// End only a session this canvas started. Logical widget focus is independent.
        void stopTextEntry()
        {
            if (!textActive)
                return;
            textActive = false;
            if (!Input::stopTextInput(Graphics::window()))
                SDL_Log("Could not stop text input: %s", SDL_GetError());
        }

        /**
         * @brief Apply the final focus choice after a transfer or host reactivation.
         * The current app routes one host window to one active canvas. Keep SDL active
         * between text targets, clearing any unfinished composition from the old field.
         */
        void syncTextEntry()
        {
            auto* target = focusedWidget();
            if (!hostFocused || !target || !target->acceptsTextInput())
            {
                stopTextEntry();
                return;
            }
            if (textActive)
            {
                if (Input::clearComposition(Graphics::window()))
                    return;
                // Some backends cannot clear composition independently.
                stopTextEntry();
            }
            textActive = Input::startTextInput(Graphics::window());
            if (!textActive)
                SDL_Log("Could not start text input: %s", SDL_GetError());
        }

        /**
         * @brief Check a candidate at the moment of transfer, including after loss callbacks.
         * @param widget Borrowed member of this canvas.
         * @return Whether this live control permits logical keyboard focus.
         */
        static bool eligible(const Widget& widget)
        {
            return widget.policy != FocusPolicy::None && widget.isVisible() &&
                   !widget.isPendingDestruction() && widget.acceptsFocus();
        }

        /**
         * @brief Finish loss before announcing gain. Reject recursive requests during either callback.
         * @param next Candidate in this tree, or nullptr to release focus.
         * @param reason Cause reported to both recipients.
         * @return Whether the requested state was reached.
         */
        bool changeFocus(Widget* next, FocusReason reason)
        {
            if (changingFocus || (next && !eligible(*next)))
                return false;
            if (next == focused)
                return true;

            changingFocus = true;
            if (auto* previous = std::exchange(focused, nullptr))
            {
                previous->focused = false;
                notifyDirect(InteractionEventType::FocusLost, previous,
                             previous->isPendingDestruction() ? FocusReason::Destruction : reason);
            }
            // A loss listener may have retired or disabled the proposed recipient.
            if (next && eligible(*next))
            {
                focused = next;
                focused->focused = true;
                notifyDirect(InteractionEventType::FocusGained, focused, reason);
            }
            changingFocus = false;
            if (focused && !eligible(*focused))
                changeFocus(nullptr, FocusReason::Programmatic);
            else
                syncTextEntry();
            return focused == next;
        }

        /**
         * @brief Find the nearest click-focusable ancestor. Preserve focus on passive widgets.
         * @param hit Physical hit, or nullptr for a miss. Only empty space inside this canvas clears focus.
         */
        void focusFromClick(Widget* hit)
        {
            if (!hit)
            {
                const auto clip = clipBounds();
                if (lastPosition.x >= clip.x && lastPosition.x < clip.x + clip.w &&
                    lastPosition.y >= clip.y && lastPosition.y < clip.y + clip.h)
                    changeFocus(nullptr, FocusReason::Pointer);
                return;
            }
            for (auto* w = hit; w != &root; w = w->parent)
            {
                if ((w->policy == FocusPolicy::Interaction || w->policy == FocusPolicy::ClickOnly) && eligible(*w))
                {
                    changeFocus(w, FocusReason::Pointer);
                    return;
                }
            }
        }

        /**
         * @brief Gather Tab stops in tree order, skipping retiring branches.
         * @param widget Current root or descendant.
         * @param[in,out] stops Borrowed eligible widgets for this navigation step.
         */
        static void collectStops(Widget& widget, std::vector<Widget*>& stops)
        {
            if (widget.pendingDestruction || widget.visibility() != Visibility::Visible)
                return;
            if (widget.policy == FocusPolicy::Interaction && widget.acceptsFocus())
                stops.push_back(&widget);
            // Reconstruct creation order only where raising changed the sibling list.
            if (std::ranges::is_sorted(widget.children, {}, &Widget::creationOrder))
            {
                for (const auto& child : widget.children)
                    collectStops(*child, stops);
                return;
            }
            std::vector<Widget*> branches;
            for (const auto& child : widget.children)
                branches.push_back(child.get());
            std::ranges::sort(branches, {}, &Widget::creationOrder);
            for (auto* branch : branches)
                collectStops(*branch, stops);
        }

        /**
         * @brief Traverse Tab stops on demand, independent of strata and window raising.
         * @param backwards Shift+Tab starts at the last stop and wraps in reverse.
         * @return Whether a stop accepted focus, including wrapping to a sole stop.
         */
        bool advanceFocus(bool backwards)
        {
            std::vector<Widget*> stops;
            collectStops(root, stops);
            if (stops.empty())
                return false;
            if (backwards)
                std::ranges::reverse(stops);
            auto next = std::ranges::find(stops, focused);
            if (next == stops.end() || ++next == stops.end())
                next = stops.begin();
            return changeFocus(*next, FocusReason::Tab);
        }

        /**
         * @brief Dispatch to the original focus owner before default Tab navigation.
         * @param input Original event. Consumption suppresses default navigation.
         * @param key Borrowed physical key transition.
         */
        void routeKey(Input::Event& input, const Input::Key& key)
        {
            if (auto* target = focusedWidget())
            {
                KeyEvent event(input, key, target);
                route(event);
            }
            if (!input.handled() && key.action == Input::KeyAction::Down && key.code == SDLK_TAB &&
                !(key.modifiers & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) &&
                advanceFocus((key.modifiers & SDL_KMOD_SHIFT) != 0))
                input.consume();
        }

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
                    if (w->pendingDestruction || w->visibility() != Visibility::Visible ||
                        w->mode == HitTestMode::Disabled ||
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
            if (hit == hoveredTarget || changingHover)
                return;

            changingHover = true;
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
                notifyDirect(InteractionEventType::PointerLeave, w);
            }
            // Leave or cancel callbacks may have retired the proposed target.
            hoveredTarget = shared == &root ? nullptr : shared;
            for (auto* w : std::views::reverse(entering))
            {
                if (w->isPendingDestruction() || !w->isVisible())
                    break;
                hoveredTarget = w;
                w->hovered = true;
                notifyDirect(InteractionEventType::PointerEnter, w);
            }
            changingHover = false;
            // A transition listener can hide the proposed target. Keep only a complete hit path.
            if (hoveredTarget && (hoveredTarget != hit || !hoveredTarget->isVisible()))
                changeHover(nullptr);
        }

        /// Release input held by newly invisible branches. Active transitions recheck their own result.
        void releaseHiddenInput()
        {
            if (capture.owner && !capture.owner->isVisible())
                cancelCapture();
            if (hoveredTarget && !hoveredTarget->isVisible())
                changeHover(nullptr);
            if (focused && !focused->isVisible())
                changeFocus(nullptr, FocusReason::Programmatic);
        }

        /// Clear both capture records before notifying the previous owner of cancellation.
        void cancelCapture()
        {
            if (!capture.owner)
                return;
            const auto previous = capture;
            previous.owner->captured = false;
            capture = {};
            notifyDirect(InteractionEventType::PointerCaptureCancelled, previous.owner);
        }

        /**
         * @brief Send a target-only transition, including cleanup on pending widgets.
         * @param type Hover path change or interrupted capture.
         * @param widget Live recipient borrowed for this call.
         * @param reason Cause for keyboard focus notifications only.
         */
        void notifyDirect(InteractionEventType type, Widget* widget, FocusReason reason = FocusReason::None)
        {
            InteractionEvent event{type, *this, *widget, reason};
            widget->dispatchInteractionEvent(event);
        }

        /**
         * @brief Set the recipient, phase and local coordinates before invoking handlers.
         * @tparam T Concrete routed event type.
         * @param event Shared event updated for this visit.
         * @param widget Borrowed recipient on the current route.
         * @param phase Handler group to invoke.
         * @return True when propagation may continue to another widget.
         */
        template<typename T>
        bool visit(T& event, Widget* widget, RoutePhase phase)
        {
            event.current = widget;
            event.stage = phase;
            if constexpr (std::is_same_v<T, PointerEvent>)
            {
                const auto area = widget->canvasBounds();
                event.local = {event.position.x - area.x, event.position.y - area.y};
                widget->dispatchPointerEvent(event);
            }
            else
                widget->dispatchKeyEvent(event);
            return !event.propagationStopped();
        }

        /**
         * @brief Dispatch through ancestors, the target and back through ancestors.
         * @param input Original event carrying consumption state.
         * @param pointer Sample borrowed from input.
         * @return Borrowed original target, or nullptr if absent, hidden or already pending.
         * @note Motion and matching release follow capture. Other buttons and wheel
         * follow physical hover. The route survives destroy() until dispatch finishes.
         */
        Widget* routePointer(Input::Event& input, const Input::Pointer& pointer)
        {
            updateHover(pointer.position);
            const bool releasing = capture.owner && pointer.action == Input::PointerAction::Up &&
                                   pointer.button == capture.button;
            const bool captured = capture.owner && (releasing || pointer.action == Input::PointerAction::Move);
            auto* target = captured ? capture.owner : hoveredTarget;

            const bool leftPress = pointer.action == Input::PointerAction::Down && pointer.button == SDL_BUTTON_LEFT;
            if (leftPress)
                focusFromClick(target);
            // Focus handlers may have retired the original hit.
            if (!target || target->isPendingDestruction() || !target->isVisible())
                return nullptr;

            if (leftPress)
            {
                for (auto* branch = target; branch != &root; branch = branch->parent)
                    if (branch->isWindow())
                    {
                        bringToFront(*branch);
                        break;
                    }
            }

            PointerEvent event(capture, input, pointer, target, pointerPosition());
            route(event, releasing);
            return target;
        }

        /**
         * @brief Keep a fixed route through capture, target and bubble even if focus changes.
         * @tparam T Concrete routed event type.
         * @param event Synchronous dispatch with a live target chosen before traversal.
         * @param releasing End matching pointer capture after target, or cancel if intercepted.
         */
        template<typename T>
        void route(T& event, bool releasing = false)
        {
            std::vector<Widget*> ancestors;
            for (auto* parent = event.target->parent; parent != &root; parent = parent->parent)
                ancestors.push_back(parent);
            for (auto* widget : std::views::reverse(ancestors))
            {
                if (!visit(event, widget, RoutePhase::Capture) || !event.target->isVisible())
                {
                    // An intercepted release cannot leave the target pressed.
                    if (releasing)
                        cancelCapture();
                    return;
                }
            }

            visit(event, event.target, RoutePhase::Target);
            if constexpr (std::is_same_v<T, PointerEvent>)
                if (releasing)
                    event.releasePointer();
            if (!event.propagationStopped())
                for (auto* widget : ancestors)
                    if (!widget->isVisible() || !visit(event, widget, RoutePhase::Bubble))
                        break;
        }

        /// Invisible owner of top-level widgets and bridge to the canvas scheduler.
        class Root : public Widget
        {
        public:
            /**
             * @brief Anchor the ownership tree at local coordinate zero.
             * @param owner Enclosing canvas that outlives this root.
             * @param context Parentless context carrying the canvas theme snapshot.
             */
            Root(Canvas& owner, const WidgetContext& context) : Widget(context, {}, {}), owner(owner) {}

        private:
            /**
             * @param target Requesting widget in this tree, or nullptr to release focus.
             * @return Whether the canvas accepted the explicit request.
             */
            bool requestFocus(Widget* target) override
            {
                return owner.changeFocus(target, FocusReason::Programmatic);
            }

            /// Adjust only top-level allocations before descendants arrange. Preserve all position requests.
            void arrangeChildren() override
            {
                Widget::arrangeChildren();
                for (const auto& child : childWidgets())
                    if (child->participatesInLayout())
                        arrangeChild(*child, constrainToBounds(child->localBounds(), desiredSize()));
            }

            /// Supply the required draw hook without producing visible content.
            void draw(SDL_Renderer*, const SDL_FRect&) const override {}
            /// Forward descendant changes to the canvas's coalesced rebuild.
            void invalidateDrawOrder() override { owner.invalidateDrawOrder(); }
            /// Release focus, hover and capture without waiting for another pointer event.
            void releaseHiddenInput() override { owner.releaseHiddenInput(); }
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
         * Clear affected capture, hover and focus, then refresh the borrowed
         * draw and hit lists while all widget addresses are still valid. Cleanup notifications
         * run before managed subscriptions are disconnected across all retiring branches.
         * @warning Borrowed references into swept branches expire during this call.
         * @see Widget::destroy()
         */
        void processDestruction()
        {
            // Cleanup callbacks can retire another branch. Resolve every borrowed
            // pointer before releasing any ownership, even without a render pass.
            while (true)
            {
                if (capture.owner && capture.owner->isPendingDestruction())
                    cancelCapture();
                else if (hoveredTarget && hoveredTarget->isPendingDestruction())
                    changeHover(nullptr);
                else if (focused && focused->isPendingDestruction())
                    changeFocus(nullptr, FocusReason::Destruction);
                else
                    break;
            }

            ensureDrawOrder();
            // A destructor may emit a signal observed by a different retiring branch.
            root.disconnectRetiringWidgets(false);
            root.sweepDestroyedChildren();
        }

        /**
         * @brief Reorder root branches or just the window positions within a nested host.
         * @param widget Direct canvas child or hosted window belonging to this canvas.
         * @param toFront True to draw last among peers within each layer, false to draw first.
         * @return False for another canvas, an ineligible child or an unchanged order.
         */
        bool reorder(Widget& widget, bool toFront)
        {
            auto* host = widget.parent;
            if (!host || (host != &root && !widget.isWindow()))
                return false;
            auto* owner = &widget;
            while (owner->attached)
                owner = owner->parent;
            if (owner != &root)
                return false;

            // Swap only eligible slots. Ordinary host children retain their positions.
            auto& siblings = host->children;
            auto move = [&](auto first, auto end) {
                auto current = std::find_if(first, end, [&](const auto& item) { return item.get() == &widget; });
                if (current == end)
                    return false;
                auto initial = current;
                for (auto next = current + 1; next != end; ++next)
                    if (host == &root || (*next)->isWindow())
                    {
                        std::iter_swap(current, next);
                        current = next;
                    }
                return current != initial;
            };
            if (!(toFront ? move(siblings.begin(), siblings.end()) : move(siblings.rbegin(), siblings.rend())))
                return false;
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
         * @brief Append visible live descendants in parent-first sibling order within each layer.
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
                if (child->pendingDestruction || child->visibility() != Visibility::Visible)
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
        bool changingHover = false; ///< Finish the current path before responding to visibility callbacks.
        Widget* focused = nullptr; ///< Logical keyboard owner until transfer or EndFrame cleanup.
        bool changingFocus = false; ///< Reject reentrant changes while delivering focus notifications.
        bool hostFocused = true; ///< Suspend keys while hidden or outside host keyboard focus.
        bool textActive = false; ///< SDL text entry started for the focused widget on this host.
        Internal::PointerCapture capture; ///< Borrowed drag owner and initiating mouse button.
        /// Borrowed widgets in back-to-front order, excluding invisible and pending branches after a rebuild.
        std::array<std::vector<Widget*>, layerCount> layers;
        /// Eligible subset of layers, searched in reverse for the topmost hit.
        std::array<std::vector<Widget*>, layerCount> hitLayers;
        bool dirty = false; ///< A hierarchy, order or eligibility change invalidated both lists.
        Scheduling::TaskRegistration rebuildTask; ///< Coalesced PreRender refresh.
        Scheduling::TaskRegistration destructionTask; ///< EndFrame sweep shared by all pending branches.
    };
}
