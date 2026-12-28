/**
 * @file
 * @brief An in-app panel with a title bar and a separate content area.
 * @ingroup ui
 */
#pragma once

#include "Button.hpp"
#include "Container.hpp"
#include "Label.hpp"
#include "Panel.hpp"

namespace UI
{
    /// Action taken by a window's optional title-bar X.
    enum class CloseBehaviour
    {
        Destroy, ///< Request deferred destruction of the window and its contents.
        Hide     ///< Retain the entire window for reopening with Widget::show().
    };

    /**
     * @brief An in-app panel with a title bar and a separate content area.
     * @ingroup ui
     * A left press anywhere in the window raises it within its strata, even
     * when moving is disabled. Only a direct title-bar press starts a drag.
     * setCollapsed(true) keeps the bar usable. Widget::collapse() removes the entire window from layout.
     * @code
     * auto& tools = canvas.create<UI::Window>({
     *     .size = {.width = UI::Dimension::fixed(280), .height = UI::Dimension::fixed(320)}, .title = "Tools",
     *     .allowsClosing = true, .closeBehaviour = UI::CloseBehaviour::Hide,
     *     .allowsMoving = true, .allowsCollapsing = true
     * });
     * tools.setCollapsed(true);
     * @endcode
     */
    class Window : public Panel
    {
        friend class Canvas;

    public:
        /// Windows share a canvas-wide sibling order.
        static constexpr bool canvasOnly = true;

        /// Settings used to build the title and content panels at construction.
        struct Options
        {
            /// Optional diagnostic name copied into the widget.
            std::string_view name = {};
            /// Independent width and height requests. Omitted axes are fixed at zero.
            SizeRequest size = {};
            /// Default inside top left. A container parent overrides both positioning modes.
            Position position = {};
            /// Replace the inherited theme for this widget and its descendants.
            std::optional<Theme> theme = {};
            /// False excludes this widget from ordinary parent measurement. Containers ignore this flag.
            bool affectsParentSize = true;
            /// Allow destroy() on this widget. Parent destruction always removes it.
            bool allowDirectDestruction = true;
            /// Ways to acquire keyboard focus. Explicit focus is allowed for every policy except None.
            FocusPolicy focusPolicy = FocusPolicy::None;
            /// Null-terminated UTF-8 title copied into the title label.
            const char* title;
            /// Borrowed engine shared by the title and close control.
            TTF_TextEngine* engine = Graphics::textEngine();
            /// Replace the theme's window style for this widget only.
            std::optional<WindowStyle> style = {};
            /// Override the content margins below the bar.
            std::optional<Padding> padding = {};
            /// Override the title style and any title control that inherits it.
            TextStyle textStyle = {};
            /// Optional borrowed override for the title style's font only.
            TTF_Font* font = nullptr;
            /// Add a title-bar X. Protected windows allow Hide but omit a destructive X.
            bool allowsClosing = false;
            /// Choose what the X does. Explicit destroy() still follows allowDirectDestruction.
            CloseBehaviour closeBehaviour = CloseBehaviour::Destroy;
            /// Allow left-button title-bar dragging. Moving the window replaces alignment with manual positioning.
            bool allowsMoving = false;
            /// Add a title button to fold or expand the content. Code can always call setCollapsed().
            bool allowsCollapsing = false;
        };

    protected:
        /**
         * @brief Build a title bar and content panel whose final rectangles follow the window.
         * @param selected Effective theme supplied by the parent or canvas.
         * @param options Geometry, title and shared text resources.
         * @see valid()
         */
        Window(ThemeHandle selected, const Options& options)
            : Window(selected, options, options.style.value_or(selected->window)) {}

    private:
        /**
         * @brief Apply local overrides before creating internal widgets.
         * @param selected Theme passed on to descendants.
         * @param options Instance settings including any text and padding overrides.
         * @param appearance Local window style or the one selected by the theme.
         */
        Window(ThemeHandle selected, const Options& options, const WindowStyle& appearance)
            : Panel(selected, {.name = options.name, .size = options.size, .position = options.position,
                     .padding = options.padding.value_or(appearance.padding),
                     .affectsParentSize = options.affectsParentSize,
                     .allowDirectDestruction = options.allowDirectDestruction,
                     .focusPolicy = options.focusPolicy,
                     .background = appearance.background}),
              titleHeight(std::max(0.0f, appearance.titleHeight)),
              titleGap(appearance.titlePadding.right),
              closeBehaviour(options.closeBehaviour),
              titleBar(createChild<Panel>({
                  .name = "TitleBar",
                  .size = {.width = Dimension::stretch(), .height = Dimension::fixed(titleHeight)},
                  .padding = appearance.titlePadding,
                  .affectsParentSize = false,
                  .allowDirectDestruction = false,
                  .background = appearance.titleBackground
              })),
              titleLabel(titleBar.createChild<Label>({
                  .name = "Title",
                  .size = {.width = Dimension::dynamic(), .height = Dimension::dynamic()},
                  .position = Position::aligned({.anchor = Point::Left, .alignment = Point::Left}),
                  .allowDirectDestruction = false,
                  .engine = options.engine,
                  .textStyle = options.textStyle.orDefault(
                      appearance.titleTextStyle.orDefault(selected->window.titleTextStyle)),
                  .font = options.font,
                  .text = options.title
              })),
              contentPanel(createChild<Panel>({
                  .name = "Content",
                  .size = {.width = Dimension::dynamic(), .height = Dimension::dynamic()},
                  .position = Position::aligned({
                      .anchor = Point::TopLeft,
                      .alignment = Point::TopLeft,
                      .offset = {.y = titleHeight}
                  }),
                  .padding = Padding{},
                  .allowDirectDestruction = false,
                  .background = SDL_Color{0, 0, 0, 0}
              }))
        {
            if (options.allowsMoving)
            {
                auto& input = titleBar.pointer();
                dragStart = input.down.connect(this, &Window::beginDrag);
                dragMove = input.move.connect(this, &Window::followPointer);
                dragEnd = input.up.connect(this, &Window::followPointer);
            }

            const bool canClose = options.allowsClosing &&
                                  (closeBehaviour == CloseBehaviour::Hide || options.allowDirectDestruction);
            if (!options.allowsCollapsing && !canClose)
                return;

            // Button order follows creation order. Match the right inset to the vertical clearance.
            const float available = std::max(0.0f, titleHeight - titleBar.padding.extent().height);
            const float side = std::clamp(appearance.closeSize, 0.0f, available);
            titleBar.padding.right = (available - side) / 2;
            controls = &titleBar.createChild<Container>({
                .name = "TitleControls",
                .size = {.width = Dimension::dynamic(), .height = Dimension::dynamic()},
                .position = Position::aligned({.anchor = Point::Right, .alignment = Point::Right}),
                .allowDirectDestruction = false,
                .direction = Direction::Horizontal
            });

            auto titleStyle = options.textStyle.orDefault(
                appearance.titleTextStyle.orDefault(selected->window.titleTextStyle));
            if (options.font)
                titleStyle.font = options.font;
            const auto addButton = [&](const char* name, const char* glyph, ButtonStyle style) {
                style.textStyle = style.textStyle.orDefault(titleStyle);
                return &controls->createChild<Button>({
                    .name = name,
                    .size = {.width = Dimension::fixed(side), .height = Dimension::fixed(side)},
                    .allowDirectDestruction = false,
                    .text = glyph,
                    .engine = options.engine,
                    .style = style
                });
            };
            if (options.allowsCollapsing)
            {
                collapseButton = addButton("CollapseButton", "▲", appearance.collapseButton);
                collapseConnection = collapseButton->clicked.connect(this, &Window::toggleCollapsed);
            }
            if (canClose)
            {
                closeButton = addButton("CloseButton", "X", appearance.closeButton);
                closeConnection = closeButton->clicked.connect(this, &Window::close);
            }
        }

    public:
        /**
         * @brief Access the panel beneath the title bar.
         * @return Borrowed panel owned by this window. Its origin includes window padding below the title.
         * @note Its desired size wraps children. Its arranged size fills the padded window
         * below the bar. Read localBounds() after layout for that allocation.
         */
        Panel& content() { return contentPanel; }

        /// @return True while the content is collapsed, independent of whole-window visibility.
        bool isCollapsed() const { return contentPanel.visibility() == Visibility::Collapsed; }

        /**
         * @brief Keep the title bar available while removing content from layout and input.
         * @param collapsed True folds the window. False restores the content and normal sizing rules.
         * @note Child visibility settings survive. Hiding and showing the window preserves this state.
         */
        void setCollapsed(bool collapsed)
        {
            if (collapsed != isCollapsed())
                contentPanel.setVisibility(collapsed ? Visibility::Collapsed : Visibility::Visible);
        }

        /// @return Original sizing with height pinned to the bar only while the content is collapsed.
        SizeRequest layoutSize() const override
        {
            auto rules = size;
            if (isCollapsed())
                rules.height = Dimension::fixed(titleHeight);
            return rules;
        }

        /**
         * @brief Check title bar creation.
         * @return True when the title and all enabled controls are ready.
         */
        bool valid() const
        {
            return titleLabel.valid() &&
                   (!collapseButton || (collapseButton->valid() && collapseConnection.connected())) &&
                   (!closeButton || (closeButton->valid() && closeConnection.connected()));
        }

    private:
        /// @return True so the canvas raises the whole window even for presses on controls.
        bool raisesOnPress() const override { return true; }

        /**
         * @brief Remember the point grabbed on the title bar for the entire drag.
         * @param event Direct title-bar press. Child controls receive their own presses.
         */
        void beginDrag(PointerEvent& event)
        {
            if (event.pointer.button == SDL_BUTTON_LEFT && event.capturePointer())
            {
                event.consume();
                grabPoint = event.localPosition();
            }
        }

        /**
         * @brief Keep the original grab point under the pointer wherever the canvas permits.
         * @param event Captured motion or final release in canvas coordinates.
         * @note Each axis stays at its edge until the pointer brings the grab point back in range.
         */
        void followPointer(PointerEvent& event)
        {
            if (!titleBar.hasPointerCapture() ||
                (event.pointer.action == Input::PointerAction::Up && event.pointer.button != SDL_BUTTON_LEFT))
                return;

            event.consume();
            const auto extent = parentExtent();
            const auto visible = localBounds();
            const auto area = constrainToCanvas({
                event.canvasPosition().x - grabPoint.x, event.canvasPosition().y - grabPoint.y,
                visible.w, visible.h
            }, extent);

            // A click or continued pressure against an edge must not commit a temporary resize correction.
            if (area.x == visible.x && area.y == visible.y)
                return;

            // Windows belong directly to the canvas, so the visible top left is the manual position.
            position = Position::manual({.x = area.x, .y = area.y});
        }

        /// Toggle only the content so the same button can expand the window again.
        void toggleCollapsed(Button&) { setCollapsed(!isCollapsed()); }

        /// Hide reusable windows immediately or request the usual deferred destruction.
        void close(Button&)
        {
            if (closeBehaviour == CloseBehaviour::Hide)
                hide();
            else
                destroy();
        }

        /**
         * @brief Fit expanded content and title. Keep the last expanded width when folded.
         * @return Width accommodating the title, optional controls and participating
         * children. Content starts at titleHeight, so its measured bottom already
         * includes the bar. The bar itself never feeds allocated width back into sizing.
         */
        Size measure() const override
        {
            const auto children = Widget::measure();
            const float controlsWidth = controls ? controls->desiredSize().width + titleGap : 0;
            const float titleWidth = titleBar.padding.extent().width + titleLabel.desiredSize().width;
            return {std::max({children.width, titleWidth + controlsWidth, isCollapsed() ? expandedWidth : 0.0f}),
                    std::max(children.height, titleHeight)};
        }

        /// Allocate the bar and content. Only the canvas clips overflow beyond the window.
        void arrangeChildren() override
        {
            Widget::arrangeChildren();
            const auto area = localBounds();
            arrangeChild(titleBar, {0, 0, area.w, titleHeight});
            // Follow direct content().collapse()/show() calls as well as the title control.
            if (collapseButton && arrowPointsDown != isCollapsed())
            {
                if (collapseButton->setText(isCollapsed() ? "▼" : "▲"))
                    arrowPointsDown = isCollapsed();
            }
            if (isCollapsed())
                return;
            expandedWidth = area.w;
            // The normal inside placement already includes the title offset and window padding.
            auto content = contentPanel.localBounds();
            const auto insets = padding.extent();
            content.w = std::max(0.0f, area.w - insets.width);
            content.h = std::max(0.0f, area.h - titleHeight - insets.height);
            arrangeChild(contentPanel, content);
        }

        float titleHeight; ///< Nonnegative bar height and content origin offset in canvas units.
        float titleGap; ///< Minimum title-to-controls gap during dynamic width measurement.
        float expandedWidth = 0; ///< Last expanded width keeps dynamic titles from shrinking on collapse.
        const CloseBehaviour closeBehaviour; ///< Title-bar action selected at construction.
        // Construct the bar before its label. Internal children reject direct destruction.
        Panel& titleBar;     ///< Borrowed top panel owned by this window.
        Label& titleLabel;   ///< Borrowed caption owned by the title bar.
        Panel& contentPanel; ///< Borrowed child that anchors application content below the bar.
        Container* controls = nullptr; ///< Right-aligned row owned by the title bar when buttons are requested.
        Button* collapseButton = nullptr; ///< Optional leftmost button owned by the row.
        bool arrowPointsDown = false; ///< Last caption applied, avoiding updates on unchanged layouts.
        Events::Connection collapseConnection; ///< Disconnect before releasing the controls.
        Button* closeButton = nullptr; ///< Optional rightmost button owned by the row.
        Events::Connection closeConnection; ///< Disconnect before the base widget releases the title bar.
        SDL_FPoint grabPoint = {}; ///< Fixed offset from the title bar's top left during capture.
        Events::Connection dragStart; ///< Direct press listener for movable windows.
        Events::Connection dragMove; ///< Track motion even beyond the title bar during capture.
        Events::Connection dragEnd; ///< Include the final release position before capture ends.
    };
}
	
