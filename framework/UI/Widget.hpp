/**
 * @file
 * @brief Base for UI elements that own and render a tree of children.
 * @ingroup ui
 */
#pragma once

#include "Layout.hpp"
#include "Theme.hpp"
#include "../Events/Subscriber.hpp"
#include <concepts>
#include <optional>
#include "Events/PointerEvent.hpp"
#include "Events/KeyEvent.hpp"
#include "Events/TextEvent.hpp"
#include "Events/InteractionEvent.hpp"
#include <SDL3/SDL.h>
#include <memory>
#include <stdexcept>
#include <string>
#include <typeinfo>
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
    class Widget;
    class Window;

    /**
     * @brief Parent and resolved theme supplied by the widget tree during construction.
     * @ingroup ui
     * Forward the context to the base constructor. The base retains the parent and
     * theme, so derived constructors can use ancestor() and theme() immediately.
     * Do not store a reference to this temporary context.
     * @code
     * MyPanel(const UI::WidgetContext& context, const Options& options)
     *     : UI::Panel(context, options) {}
     * @endcode
     */
    struct WidgetContext
    {
        ThemeHandle theme; ///< Required immutable snapshot, including any local theme override.
        Widget* parent = nullptr; ///< Intended owner, null for the canvas root or a standalone widget.
    };

    /**
     * @brief Canvas layers in back-to-front order. Inherit resolves to the
     * nearest explicit ancestor layer, defaulting to Medium at the root.
     * @ingroup ui
     */
    enum class Strata { Background, Low, Medium, High, Tooltip, Inherit };

    /**
     * @brief Local visibility. An ancestor can suppress the entire branch without changing this choice.
     * @ingroup ui
     */
    enum class Visibility
    {
        Visible,   ///< Participate in layout, drawing and input under the usual widget policies.
        Hidden,    ///< Reserve layout space, including container spacing, without drawing or input.
        Collapsed  ///< Skip layout, drawing and input while retaining the widget and its children.
    };

    /**
     * @brief Keyboard focus acquisition. Every policy except None allows explicit focus().
     * @ingroup ui
     */
    enum class FocusPolicy
    {
        None,         ///< Never receive keyboard focus. An ordinary click preserves existing focus.
        Programmatic, ///< Only focus() can grant focus.
        Interaction,  ///< Left clicks and Tab can grant focus.
        ClickOnly     ///< Left clicks can grant focus. Tab skips this widget.
    };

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
     * @brief Caller settings common to widgets. Omitted policies defer to the concrete widget.
     * @ingroup ui
     * Explicit false and FocusPolicy::None override defaults. A partial initializer such as
     * .widget = {.name = "Save"} preserves a button's click and Tab focus.
     */
    struct WidgetOptions
    {
        std::string name = {}; ///< Owned diagnostic name copied to the widget at construction.
        std::optional<Theme> theme = {}; ///< Replace the inherited theme for this widget and its descendants.
        std::optional<FocusPolicy> focusPolicy = {}; ///< Override the initial keyboard focus policy.
        std::optional<HitTestMode> hitTestMode = {}; ///< Override local pointer targeting. Ancestor restrictions still apply.
        /// Set true to permit destroy(). By default only the owner can release this widget.
        std::optional<bool> allowDirectDestruction = {};
    };

    /**
     * @brief Fallbacks supplied by the widget implementation, independent of caller initialization.
     * @ingroup ui
     * Pass these to the base constructor so a partial WidgetOptions cannot reset them.
     */
    struct WidgetDefaults
    {
        FocusPolicy focusPolicy = FocusPolicy::None; ///< Initial keyboard focus policy.
        HitTestMode hitTestMode = HitTestMode::Enabled; ///< Local pointer targeting.
        bool affectsParentSize = true; ///< Participate in ordinary dynamic parent measurement.
        bool allowDirectDestruction = false; ///< Independent removal by destroy() is opt-in.
        Insets padding = {}; ///< Effective style margins for Padding::inherit().

        /**
         * @brief Labels and containers accept direct hits when clicks can grant focus.
         * @param options Caller settings. Explicit hit-test overrides are applied by Widget.
         * @return Defaults for a widget that otherwise passes hits to its children.
         */
        static constexpr WidgetDefaults forPassiveWidget(const WidgetOptions& options)
        {
            const auto policy = options.focusPolicy.value_or(FocusPolicy::None);
            const bool clickable = policy == FocusPolicy::Interaction || policy == FocusPolicy::ClickOnly;
            return {.hitTestMode = clickable ? HitTestMode::Enabled : HitTestMode::ChildrenOnly};
        }
    };

    /**
     * @brief Base for UI elements that own and render a tree of children.
     * @ingroup ui
     */
    class Widget : public Events::Subscriber
    {
    public:
        /// Disconnect before releasing children even if construction failed before canvas attachment.
        virtual ~Widget() { disconnectSubscriptions(); }

        /// @return The theme inherited by new children, independent of local style overrides.
        const Theme& theme() const { return *activeTheme; }

        /**
         * @brief Search from the immediate parent upwards, excluding this widget.
         * @tparam T Widget type or interface implemented by an ancestor.
         * @return Nearest matching ancestor, or nullptr. The pointer borrows the tree.
         * @note Available after base construction, including inside nested child constructors.
         * An ancestor still being built exposes only its current construction type.
         * Only use members it has already initialised. Avoid lookup during teardown.
         * @code
         * if (auto* window = findAncestor<UI::Window>())
         *     window->setCollapsed(true);
         * @endcode
         */
        template<typename T>
        [[nodiscard]] T* findAncestor() const
        {
            for (auto* current = parent; current; current = current->parent)
                if (auto* match = dynamic_cast<T*>(current))
                    return match;
            return nullptr;
        }

        /**
         * @brief Require a particular ancestor, including during construction.
         * @tparam T Required widget type or interface.
         * @return Borrowed reference to the nearest match, following findAncestor() rules.
         * @throws std::logic_error With the widget path and requested type if no ancestor matches.
         * @code
         * auto& viewport = ancestor<EditorViewport>();
         * @endcode
         */
        template<typename T>
        [[nodiscard]] T& ancestor() const
        {
            if (auto* match = findAncestor<T>())
                return *match;
            throw std::logic_error(debugPath() + " requires an ancestor of type " + typeid(T).name());
        }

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

        /// @return Local setting, independent of ancestor visibility. Defaults to Visible.
        Visibility visibility() const { return localVisibility; }

        /// @return True if this widget and all its ancestors are Visible.
        bool isVisible() const
        {
            return localVisibility == Visibility::Visible && (!parent || parent->isVisible());
        }

        /// @return Whether this branch still occupies layout space, including when hidden.
        bool participatesInLayout() const
        {
            return occupiesSlot() && (!parent || parent->participatesInLayout());
        }

        /**
         * @brief Change local visibility without altering child settings or requested geometry.
         * @param next New setting. Hiding or collapsing releases input in this branch, including
         * normal focus-loss submission. Layout settles on the next canvas layout pass.
         * @code
         * window.content().collapse();
         * window.hide();
         * window.show(); // Content remains collapsed.
         * @endcode
         */
        void setVisibility(Visibility next)
        {
            if (localVisibility == next)
                return;
            localVisibility = next;
            if (next == Visibility::Collapsed)
                clearLayout();
            invalidateDrawOrder();
            if (next != Visibility::Visible)
                releaseHiddenInput();
        }

        /// Restore local visibility. Hidden or collapsed ancestors still suppress this branch.
        void show() { setVisibility(Visibility::Visible); }

        /// Hide the branch while retaining its layout space.
        void hide() { setVisibility(Visibility::Hidden); }

        /// Remove the entire branch from layout, including any title bar.
        void collapse() { setVisibility(Visibility::Collapsed); }

        /// Switch between visible and hidden locally. A collapsed widget becomes visible.
        void toggleVisibility() { localVisibility == Visibility::Visible ? hide() : show(); }

        /// Independent width and height requests. Omitted axes are fixed at zero.
        SizeRequest size;

        /// Manual top-left coordinates or aligned placement. Containers override both.
        Position position;

        /**
         * @brief Read the sizing rules used for measurement and allocation.
         * @return The requested rules unless a widget temporarily overrides them, e.g. a folded window.
         */
        virtual SizeRequest layoutSize() const { return size; }

        /// Original padding request. Changes take effect on the next layout.
        Padding padding;

        /// @return Current margins in canvas units using the style captured at construction.
        Insets resolvedInsets() const { return padding.resolve(styleInsets); }

        /// Include in ordinary parent measurement. Containers measure every participating slot.
        bool affectsParentSize;

        /// Optional diagnostic name. Names need not be unique.
        std::string name;

        /**
         * @brief Subscribe for the listener's lifetime or keep a connect() handle for individual control.
         * @return This widget's signals, allocated on first use.
         * @code
         * panel.pointer().down.subscribe(*this, &Editor::handlePress);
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

        /// @return Routed key signals, allocated on first use. Keep connections alive.
        KeyboardEvents& keyboard()
        {
            if (!keyboardListeners)
                keyboardListeners = std::make_unique<KeyboardEvents>();
            return *keyboardListeners;
        }

        /**
         * @brief Subscribe to text on a widget that overrides acceptsTextInput().
         * @return Target-only signals, allocated on first use. Keep connections alive.
         */
        TextEvents& textInput()
        {
            if (!textListeners)
                textListeners = std::make_unique<TextEvents>();
            return *textListeners;
        }

        /// @return Target-only interaction signals, allocated on first use. Keep connections alive.
        InteractionEvents& interaction()
        {
            if (!interactionListeners)
                interactionListeners = std::make_unique<InteractionEvents>();
            return *interactionListeners;
        }

        /// @return Policy chosen at construction, independent of pointer hit testing.
        FocusPolicy focusPolicy() const { return policy; }

        /// @return True while this widget holds logical focus, even when the host loses focus.
        bool hasFocus() const { return focused; }

        /**
         * @brief Request keyboard focus through the owning canvas.
         * @return False for detached, ineligible or retiring widgets and recursive transfers.
         */
        bool focus() { return requestFocus(this); }

        /// Release only this widget's focus. Other widgets keep theirs.
        void clearFocus()
        {
            if (focused)
                requestFocus(nullptr);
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
         * @brief Append an ordinary child. Windows require Canvas::create() or a host's createWindow().
         * @tparam T Widget subclass constructible from its nested Options type containing WidgetOptions widget.
         * @param options Initial configuration passed to the child.
         * @return A borrowed reference to the child owned by this widget.
         * @note Theme and constructor exceptions propagate before attachment. A failed constructor
         * releases its already constructed members and owned children during stack unwinding.
         * @warning Destruction of the child or an owning ancestor invalidates the reference.
         *
         * @code
         * auto& parent = canvas.create<UI::Panel>({
         *     .layout = {
         *         .size = {.width = UI::Dimension::fixed(200), .height = UI::Dimension::fixed(100)},
         *         .position = UI::Position::manual({.x = 20, .y = 20})
         *     }
         * });
         * auto& child = parent.createChild<UI::Panel>({
         *     .layout = {
         *         .size = {.width = UI::Dimension::fixed(60), .height = UI::Dimension::fixed(40)},
         *         .position = UI::Position::manual({.x = 8, .y = 8})
         *     }
         * });
         * child.background = {80, 160, 220, 255};
         * @endcode
         */
        template<typename T>
        T& createChild(typename T::Options options)
        {
            static_assert(!std::derived_from<T, Window>, "Use Canvas::create() or a window host's createWindow().");
            return attach(std::make_unique<T>(childContext(options.widget.theme), options));
        }

        /// @return Last measurement, initially zero. Stretched axes report only their minimum.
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
            if (isPendingDestruction() || !isVisible())
                return;
            // Include ancestor layout when rendering just one attached branch.
            Widget* top = this;
            while (top->parent)
                top = top->parent;
            top->layoutTree(origin);
            drawTree(renderer);
        }

    protected:
        /**
         * @brief Opt into window hosting by exposing this factory with a public using declaration.
         * @tparam T Window or a derived window with a matching accessible constructor.
         * @param options Window settings relative to this host. Strata inherit normally.
         * @return Borrowed window owned by this host, raised only among its direct windows.
         * @throws std::logic_error If a window or its descendant attempts to host another window.
         * @note Host layout constrains the whole window after placement. Overflow is still
         * clipped only by the canvas. Attachment and construction follow createChild().
         */
        template<typename T> requires std::derived_from<T, Window>
        T& createWindow(typename T::Options options)
        {
            for (auto* owner = this; owner; owner = owner->parent)
                if (owner->isWindow())
                    throw std::logic_error("A window cannot host a nested window");
            return attach(std::unique_ptr<T>(new T(childContext(options.widget.theme), options)));
        }

        /// @return Canvas origin used for the latest layout, including before the first draw.
        SDL_FPoint canvasOrigin() const { return layoutOrigin; }

        /**
         * @brief Override for a widget's own press behaviour, before pointer().down.
         * @param event Direct hit only. Application code can subscribe to pointer().down.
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
         * @brief Respond to wheel input over this widget.
         * @param event Borrowed input delivered before pointer().scroll listeners.
         */
        virtual void onPointerScroll(PointerEvent& event) { (void)event; }

        /**
         * @brief Respond after this widget joins the hover path. Target only.
         * @param event Borrowed transition delivered before interaction().pointerEnter listeners.
         */
        virtual void onPointerEnter(InteractionEvent& event) { (void)event; }

        /**
         * @brief Respond after this widget leaves the hover path. Target only.
         * @param event Borrowed transition delivered before interaction().pointerLeave listeners.
         */
        virtual void onPointerLeave(InteractionEvent& event) { (void)event; }

        /**
         * @brief Clear interaction state after interrupted capture. Target only.
         * @param event Borrowed transition delivered before interaction().captureCancelled listeners.
         */
        virtual void onPointerCaptureCancelled(InteractionEvent& event) { (void)event; }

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

        /// @return False when a control temporarily disallows focus, for example a disabled button.
        virtual bool acceptsFocus() const { return true; }

        /// @return Whether gaining focus starts text entry. Override for controls that accept UTF-8.
        virtual bool acceptsTextInput() const { return false; }

        /**
         * @brief Receive completed text before textInput().committed listeners.
         * @param event Borrowed UTF-8 chunk. Copy its value before retaining it.
         */
        virtual void onTextInput(TextEvent& event) { (void)event; }

        /**
         * @brief Replace the temporary composition before textInput().editing listeners.
         * @param event Borrowed preview and selection. An empty preview clears composition.
         */
        virtual void onTextEditing(TextEvent& event) { (void)event; }

        /**
         * @brief React to acquiring logical focus before focusGained listeners run.
         * @param event Target-only transition including its reason.
         */
        virtual void onFocusGained(InteractionEvent& event) { (void)event; }

        /**
         * @brief React to losing focus, possibly during deferred destruction.
         * @param event Target-only transition including its reason.
         */
        virtual void onFocusLost(InteractionEvent& event) { (void)event; }

        /**
         * @brief Handle a focused press before keyboard().down listeners.
         * @param event Key command, including any repeat flag.
         */
        virtual void onKeyDown(KeyEvent& event) { (void)event; }

        /**
         * @brief Handle a release at the current focus owner.
         * @param event Key release, potentially following a focus change.
         */
        virtual void onKeyUp(KeyEvent& event) { (void)event; }

        /**
         * @brief Intercept a focused descendant's key before its target.
         * @param event Borrowed capture-phase event.
         */
        virtual void onKeyEventCapture(KeyEvent& event) { (void)event; }

        /**
         * @brief Respond to a descendant's key after the target.
         * @param event Borrowed bubble-phase event.
         */
        virtual void onKeyEventBubble(KeyEvent& event) { (void)event; }

        /**
         * @brief Resolve shared caller overrides once against the concrete widget's defaults.
         * @param context Parent and theme resolved before descendant construction.
         * @param options Shared widget policies and diagnostic name.
         * @param layout Independent layout requests copied into the live widget.
         * @param defaults Fallback policies and style insets provided by the concrete widget.
         */
        explicit Widget(const WidgetContext& context, const WidgetOptions& options, const LayoutOptions& layout,
                        WidgetDefaults defaults = {})
            : size(layout.size), position(layout.position), padding(layout.padding),
              affectsParentSize(layout.affectsParentSize.value_or(defaults.affectsParentSize)),
              name(options.name), mode(options.hitTestMode.value_or(defaults.hitTestMode)),
              policy(options.focusPolicy.value_or(defaults.focusPolicy)),
              allowDirectDestruction(options.allowDirectDestruction.value_or(defaults.allowDirectDestruction)),
              activeTheme(context.theme), styleInsets(defaults.padding), parent(context.parent) {}

        /// @return Whether this widget permits direct destroy() requests after applying defaults.
        bool allowsDirectDestruction() const { return allowDirectDestruction; }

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

        /// @return Parent's last arranged dimensions in layout units, or zero if detached.
        Size parentExtent() const
        {
            if (!parent)
                return {};
            const auto area = parent->localBounds();
            return {area.w, area.h};
        }

        /**
         * @param point Canvas-local pointer position, already adjusted for the canvas origin.
         * @return Position relative to the parent's full rectangle, including any ancestor offsets.
         */
        SDL_FPoint parentPosition(SDL_FPoint point) const
        {
            if (!parent)
                return point;
            const auto bounds = parent->canvasBounds();
            return {point.x - bounds.x, point.y - bounds.y};
        }

        /**
         * @brief Measure natural content after all participating children have been measured.
         * @return Largest required extent on each dynamic axis, at least the combined padding.
         * @note Called only when sizing needs content. Fixed axes and limits are
         * applied by measureTree(). Read child desiredSize(), never old arrangements.
         */
        virtual Size measure() const
        {
            Size result = resolvedInsets().extent();
            for (const auto& child : children)
            {
                if (!child->occupiesSlot() || !child->affectsParentSize)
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
         * @return Full parent extent. Only inside placements reserve both padding edges.
         */
        Size measureChild(const Widget& child) const
        {
            const auto desired = child.desiredSize();
            // A zero reference isolates the anchor and offset from the unknown parent size.
            const auto zero = child.resolvePosition({}, {});
            const auto factors = child.position.alignmentFactors();
            const auto insets = child.position.usesParentPadding() ? resolvedInsets().extent() : Size{};
            Size needed = desired;
            const auto request = layoutSize();
            if (request.width.isDynamic())
                needed.width = child.fitExtent(zero.x, desired.width, factors.x, true) + insets.width;
            if (request.height.isDynamic())
                needed.height = child.fitExtent(zero.y, desired.height, factors.y, false) + insets.height;
            return needed;
        }

        /**
         * @brief Arrange direct children against the full or padded parent rectangle.
         * Overrides can replace this pass entirely or call it before overriding specific slots.
         * Descendants are arranged after this returns.
         */
        virtual void arrangeChildren()
        {
            const SDL_FRect full{0, 0, resolved.local.w, resolved.local.h};
            const auto inner = resolvedInsets().inset(full);
            for (const auto& child : children)
                if (child->occupiesSlot())
                    arrangeChild(*child, child->resolvePosition(full, inner));
        }

        /**
         * @brief Assign a child rectangle for this pass without changing its request.
         * @param child Direct child of this widget.
         * @param area Rectangle relative to this widget's top-left corner.
         * @pre Call only from arrangeChildren().
         */
        void arrangeChild(Widget& child, SDL_FRect area)
        {
            if (child.parent == this && child.occupiesSlot())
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

        /// @return Whether this branch is a locally ordered, host-constrained window.
        virtual bool isWindow() const { return false; }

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
            if (event.phase() == RoutePhase::Capture)
            {
                onPointerEventCapture(event);
                return notify(&PointerEvents::capture);
            }
            if (event.phase() == RoutePhase::Bubble)
            {
                onPointerEventBubble(event);
                return notify(&PointerEvents::bubble);
            }
            switch (event.pointer.action)
            {
                case Input::PointerAction::Down:
                    onPointerDown(event);
                    return notify(&PointerEvents::down);
                case Input::PointerAction::Up:
                    onPointerUp(event);
                    return notify(&PointerEvents::up);
                case Input::PointerAction::Move:
                    onPointerMove(event);
                    return notify(&PointerEvents::move);
                case Input::PointerAction::Scroll:
                    onPointerScroll(event);
                    return notify(&PointerEvents::scroll);
            }
        }

        /**
         * @brief Run the virtual key handler, then any listeners still permitted on this visit.
         * @param event Current keyboard route borrowed from the canvas.
         */
        void dispatchKeyEvent(KeyEvent& event)
        {
            auto notify = [&](auto signal) {
                if (keyboardListeners)
                    (keyboardListeners.get()->*signal).emitWhile(
                        [&event] { return !event.immediatePropagationStopped(); }, event);
            };
            if (event.phase() == RoutePhase::Capture)
            {
                onKeyEventCapture(event);
                return notify(&KeyboardEvents::capture);
            }
            if (event.phase() == RoutePhase::Bubble)
            {
                onKeyEventBubble(event);
                return notify(&KeyboardEvents::bubble);
            }
            if (event.key.action == Input::KeyAction::Down)
            {
                onKeyDown(event);
                return notify(&KeyboardEvents::down);
            }
            onKeyUp(event);
            notify(&KeyboardEvents::up);
        }

        /**
         * @brief Dispatch text only to this widget, virtual handler before signals.
         * @param event Borrowed text sample. Immediate propagation stop skips remaining listeners.
         */
        void dispatchTextEvent(TextEvent& event)
        {
            const bool committed = event.text.action == Input::TextAction::Committed;
            if (committed)
                onTextInput(event);
            else
                onTextEditing(event);
            if (textListeners)
            {
                auto& signal = committed ? textListeners->committed : textListeners->editing;
                signal.emitWhile([&event] { return !event.immediatePropagationStopped(); }, event);
            }
        }

        /**
         * @brief Notify this widget directly, virtual handler first, then registered listeners.
         * @param event Borrowed state change, independent of physical input.
         */
        void dispatchInteractionEvent(InteractionEvent& event)
        {
            auto notify = [&](auto signal) {
                if (interactionListeners)
                    (interactionListeners.get()->*signal).emit(event);
            };
            switch (event.type)
            {
                case InteractionEventType::PointerEnter:
                    onPointerEnter(event);
                    return notify(&InteractionEvents::pointerEnter);
                case InteractionEventType::PointerLeave:
                    onPointerLeave(event);
                    return notify(&InteractionEvents::pointerLeave);
                case InteractionEventType::PointerCaptureCancelled:
                    onPointerCaptureCancelled(event);
                    return notify(&InteractionEvents::captureCancelled);
                case InteractionEventType::FocusGained:
                    onFocusGained(event);
                    return notify(&InteractionEvents::focusGained);
                case InteractionEventType::FocusLost:
                    onFocusLost(event);
                    return notify(&InteractionEvents::focusLost);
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
            if (child->parent != this)
                throw std::logic_error("Widget constructor must forward its original parent context");
            T& reference = *child;
            children.push_back(std::move(child));
            reference.creationOrder = nextChildOrder++;
            reference.attached = true;
            invalidateDrawOrder();
            return reference;
        }

        /**
         * @brief Forward a draw or hit order change to the canvas root.
         * Detached subtrees have no canvas to notify until their parent attaches.
         */
        virtual void invalidateDrawOrder()
        {
            if (attached)
                parent->invalidateDrawOrder();
        }

        /// Forward an input eligibility change to the owning canvas, if attached.
        virtual void releaseHiddenInput()
        {
            if (attached)
                parent->releaseHiddenInput();
        }

        /// @return Local layout eligibility when the traversal has already checked ancestors.
        bool occupiesSlot() const { return !pendingDestruction && localVisibility != Visibility::Collapsed; }

        /// Discard stale measurements and positions once when a branch leaves layout.
        void clearLayout()
        {
            resolved = {};
            for (const auto& child : children)
                child->clearLayout();
        }

        /**
         * @brief Forward an explicit focus change to the owning canvas root.
         * @param target Descendant requesting focus, or nullptr to clear it.
         * @return Whether an attached canvas accepted the request.
         */
        virtual bool requestFocus(Widget* target)
        {
            return attached && parent->requestFocus(target);
        }

        /**
         * @brief Ask the owning canvas to schedule an EndFrame sweep.
         * @return True if a sweep covers the request, false for a detached tree.
         */
        virtual bool requestSweep()
        {
            return attached && parent->requestSweep();
        }

        /**
         * @brief End managed subscriptions across retiring branches before any widget destructor runs.
         * @param entireBranch True at shutdown or below a retiring ancestor. Otherwise visit only
         * marked widgets and their descendants for disconnection.
         */
        void disconnectRetiringWidgets(bool entireBranch)
        {
            const bool retiring = entireBranch || pendingDestruction;
            if (retiring)
                disconnectSubscriptions();
            for (auto& child : children)
                child->disconnectRetiringWidgets(retiring);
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

        /**
         * @brief Resolve this widget's request without changing it.
         * @param full Parent rectangle in local coordinates.
         * @param inner Parent rectangle after padding.
         * @return Local allocation. Size is resolved before applying anchors and offsets.
         */
        SDL_FRect resolvePosition(SDL_FRect full, SDL_FRect inner) const
        {
            const auto area = position.referenceArea(full, inner);
            const auto allocation = layoutSize().allocate(resolved.desired, {area.w, area.h});
            return position.resolve(area, allocation);
        }

        /**
         * @brief Measure the complete tree before assigning the root's rectangle and descending.
         * @param origin Canvas origin in renderer coordinates for this pass.
         */
        void layoutTree(SDL_FPoint origin)
        {
            measureTree();
            resolved.local = resolvePosition({}, {});
            arrangeTree({}, origin);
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
                            "For an overlay set layout.affectsParentSize = false.", debugPath().c_str(),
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
            if (!occupiesSlot())
                return;
            for (const auto& child : children)
                child->measureTree();
            const auto rules = layoutSize();
            resolved.desired = rules.measure(rules.needsContent() ? measure() : Size{});
        }

        /**
         * @brief Translate the allocated rectangle and resolve child slots before descending.
         * @param parentPosition Parent's top-left corner in canvas coordinates.
         * @param origin Canvas origin for converting input before drawing.
         */
        void arrangeTree(SDL_FPoint parentPosition, SDL_FPoint origin)
        {
            if (!occupiesSlot())
                return;
            layoutOrigin = origin;
            resolved.canvas = resolved.local;
            resolved.canvas.x += parentPosition.x;
            resolved.canvas.y += parentPosition.y;

            arrangeChildren();
            for (const auto& child : children)
            {
                // Constrain hosted windows after host layout without overwriting their requests.
                if (parent && child->isWindow() && child->occupiesSlot())
                    child->resolved.local = constrainToBounds(child->localBounds(), {resolved.local.w, resolved.local.h});
                child->arrangeTree({resolved.canvas.x, resolved.canvas.y}, origin);
            }
        }

        /**
         * @brief Draw a standalone branch using one completed layout for the whole tree.
         * @param renderer Borrowed renderer for this pass.
         */
        void drawTree(SDL_Renderer* renderer) const
        {
            if (pendingDestruction || localVisibility != Visibility::Visible)
                return;
            drawAt(renderer);
            for (const auto& child : children)
                child->drawTree(renderer);
        }

        /**
         * @brief Draw only this widget at its resolved position after layout.
         * @param renderer Borrowed renderer for the current pass.
         */
        void drawAt(SDL_Renderer* renderer) const
        {
            SDL_FRect area = canvasBounds();
            area.x += layoutOrigin.x;
            area.y += layoutOrigin.y;
            draw(renderer, area);
        }

        LayoutResult resolved; ///< Last measured size and arranged rectangles, separate from requests.
        SDL_FPoint layoutOrigin = {}; ///< Offset from canvas to renderer coordinates at layout time.
#ifndef NDEBUG
        mutable bool warnedWidth = false;  ///< Suppress repeated warnings until width fits again.
        mutable bool warnedHeight = false; ///< Suppress repeated warnings until height fits again.
#endif
        Strata assignedStrata = Strata::Inherit; ///< Local choice before resolving inheritance.
        Visibility localVisibility = Visibility::Visible; ///< Preserved when an ancestor hides or collapses.
        HitTestMode mode; ///< Local policy before ancestor restrictions.
        const FocusPolicy policy; ///< Keyboard eligibility chosen during construction.
        bool focused = false; ///< Mirrors the canvas focus owner before each transition notification.
        std::size_t creationOrder = 0; ///< Stable position for Tab traversal within this sibling group.
        std::size_t nextChildOrder = 0; ///< Monotonic even after removals and raising.
        const bool allowDirectDestruction; ///< Protects required children from independent removal.
        bool pendingDestruction = false; ///< Direct mark. Ancestor marks also retire this widget.
        bool hovered = false; ///< Updated before enter and leave callbacks.
        bool captured = false; ///< Mirrors this widget's ownership of canvas pointer capture.
        /// Allocated on first pointer() access. Virtual handlers work without this collection.
        std::unique_ptr<PointerEvents> pointerListeners;
        /// Allocated only for registered keyboard listeners.
        std::unique_ptr<KeyboardEvents> keyboardListeners;
        /// Allocated only for registered text listeners.
        std::unique_ptr<TextEvents> textListeners;
        /// Allocated on first interaction() access, independent of routed pointer listeners.
        std::unique_ptr<InteractionEvents> interactionListeners;
        /**
         * @brief Supply the child's ancestry before its constructor builds any descendants.
         * @param requested Optional replacement for the whole subtree.
         * @return This parent and the inherited or explicitly replaced theme snapshot.
         * @throws std::invalid_argument If an explicit override lacks a required font.
         */
        WidgetContext childContext(const std::optional<Theme>& requested)
        {
            return {.theme = requested ? requested->snapshot() : activeTheme, .parent = this};
        }

        ThemeHandle activeTheme; ///< Immutable styles shared with descendants until overridden.
        Insets styleInsets; ///< Style snapshot used only for inherited padding.
        Widget* const parent; ///< Borrowed from construction onwards, null at a tree root.
        bool attached = false; ///< Forward canvas requests only after the parent owns this widget.
        /// Exclusively owned children in sibling order. Moving a pointer preserves its widget's address.
        std::vector<std::unique_ptr<Widget>> children;
    };

    inline bool PointerEvent::capturePointer()
    {
        if (pointer.action != Input::PointerAction::Down || phase() != RoutePhase::Target ||
            !currentTarget()->isVisible())
            return false;
        if (capture.owner)
            return capture.owner == currentTarget() && capture.button == pointer.button;
        capture = {currentTarget(), pointer.button};
        currentTarget()->captured = true;
        return true;
    }

    inline void PointerEvent::releasePointer()
    {
        if (capture.owner == currentTarget())
        {
            currentTarget()->captured = false;
            capture = {};
        }
    }
}
 
