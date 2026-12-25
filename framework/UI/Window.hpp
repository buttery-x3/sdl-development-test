/**
 * @file
 * @brief An in-app panel with a title bar and a separate content area.
 * @ingroup ui
 */
#pragma once

#include "Button.hpp"
#include "Label.hpp"
#include "Panel.hpp"

namespace UI
{
    /**
     * @brief An in-app panel with a title bar and a separate content area.
     * @ingroup ui
     * A left press anywhere in the window raises it within its strata, even
     * when moving is disabled. Only a direct title-bar press starts a drag.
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
            /// Outer rectangle in renderer units, including the 42-unit title bar.
            SDL_FRect bounds;
            /// Anchor on this widget and alignment on its parent. Omitted fields follow parent defaults.
            Placement placement = {};
            /// Select fixed or dynamic dimensions and apply independent limits.
            Sizing sizing = {};
            /// False excludes this widget from parent sizing and container slots.
            bool affectsParentSize = true;
            /// Allow destroy() on this widget. Parent destruction always removes it.
            bool allowDirectDestruction = true;
            /// Null-terminated UTF-8 title copied into the title label.
            const char* title;
            /// Borrowed text engine that must outlive the window.
            TTF_TextEngine* engine;
            /// Borrowed title font that must outlive the window.
            TTF_Font* font;
            /// Add a title-bar X that requests deferred destruction on click.
            /// Protected windows (allowDirectDestruction = false) always omit it.
            bool allowsClosing = false;
            /// Allow left-button title-bar dragging. Preserve placement and allow canvas overflow.
            bool allowsMoving = false;
        };

    protected:
        /**
         * @brief Build a title bar and content panel whose final rectangles follow the window.
         * @param options Geometry, title and shared text resources.
         * @see valid()
         */
        explicit Window(Options options)
            : Panel({.name = options.name, .bounds = options.bounds, .placement = options.placement,
                     .sizing = options.sizing, .affectsParentSize = options.affectsParentSize,
                     .allowDirectDestruction = options.allowDirectDestruction}),
              titleBar(createChild<Panel>({
                  .name = "TitleBar",
                  .bounds = {0, 0, bounds.w, titleHeight},
                  .affectsParentSize = false,
                  .allowDirectDestruction = false,
                  .background = {39, 66, 106, 255}
              })),
              titleLabel(titleBar.createChild<Label>({
                  .name = "Title",
                  .bounds = {titleInset, 0, 0, 0},
				  .placement = {UI::Point::Left, UI::inside(UI::Point::Left)},
                  .sizing = {.width = SizeMode::Dynamic, .height = SizeMode::Dynamic},
                  .allowDirectDestruction = false,
                  .engine = options.engine,
                  .font = options.font,
                  .text = options.title
              })),
              contentPanel(createChild<Panel>({
                  .name = "Content",
                  .bounds = {0, titleHeight, bounds.w, bounds.h - titleHeight},
                  .sizing = {.width = SizeMode::Dynamic, .height = SizeMode::Dynamic},
                  .allowDirectDestruction = false,
                  .background = {0, 0, 0, 0}
              }))
        {
            if (options.allowsMoving)
            {
                auto& input = titleBar.pointer();
                dragStart = input.down.connect(this, &Window::beginDrag);
                dragMove = input.move.connect(this, &Window::followPointer);
                dragEnd = input.up.connect(this, &Window::followPointer);
            }

            if (!options.allowsClosing || !options.allowDirectDestruction)
                return;

            closeButton = &titleBar.createChild<Button>({
                .name = "CloseButton",
                .bounds = {closeInset, 0, closeSize, closeSize},
                .placement = {.anchor = Point::Right, .alignment = inside(Point::Right)},
                .affectsParentSize = false,
                .allowDirectDestruction = false,
                .text = "X",
                .engine = options.engine,
                .font = options.font,
                .style = {
                    .normal = {0, 0, 0, 0},
                    .hovered = {190, 55, 65, 255},
                    .pressed = {140, 35, 45, 255}
                }
            });
            closeConnection = closeButton->clicked.connect(this, &Window::close);
        }

    public:
        /**
         * @brief Access the panel beneath the title bar.
         * @return Borrowed panel owned by this window. Child coordinates start below the title.
         * @note Its desired size wraps children. Its arranged size fills the window
         * below the bar. Read localBounds() after layout for that allocation.
         */
        Panel& content() { return contentPanel; }

        /**
         * @brief Check title bar creation.
         * @return True when the title and any requested close control are ready.
         */
        bool valid() const
        {
            return titleLabel.valid() && (!closeButton || (closeButton->valid() && closeConnection.connected()));
        }

    private:
        /// @return True so the canvas raises the whole window even for presses on controls.
        bool raisesOnPress() const override { return true; }

        /**
         * @brief Remember the exact point grabbed on the bar. Capture owns the drag lifetime.
         * @param event Direct title-bar press. Child controls receive their own presses.
         */
        void beginDrag(PointerEvent& event)
        {
            if (event.button == SDL_BUTTON_LEFT && event.capturePointer())
                grabPoint = event.localPosition();
        }

        /**
         * @brief Keep the grabbed point under the pointer without changing anchors or sizing.
         * @param event Motion or final release, relative to the freshly laid out title bar.
         * @note Canvas releases capture after the matching up or on cancellation.
         */
        void followPointer(PointerEvent& event)
        {
            if (!titleBar.hasPointerCapture() ||
                (event.type == PointerEventType::Up && event.button != SDL_BUTTON_LEFT))
                return;

            const auto point = event.localPosition();
            const auto offset = placement.orientDelta({point.x - grabPoint.x, point.y - grabPoint.y});
            bounds.x += offset.x;
            bounds.y += offset.y;
        }

        /// Request removal of the whole window. The current event finishes before the canvas sweeps it.
        void close(Button&) { destroy(); }

        /**
         * @brief Fit content and title independently of the previous window size.
         * @return Width accommodating the title, optional close control and participating
         * children. Content starts at titleHeight, so its measured bottom already
         * includes the bar. The bar itself never feeds allocated width back into sizing.
         */
        Size measure() const override
        {
            const auto children = Widget::measure();
            // Keep the right title inset as a gap before the X on a tightly wrapped window.
            const float controlsWidth = closeButton ? closeSize + closeInset : 0;
            return {std::max(children.width, titleLabel.desiredSize().width + 2 * titleInset + controlsWidth),
                    std::max(children.height, titleHeight)};
        }

        /// Allocate the bar and remaining content after applying window limits. Overflow stays visible.
        void arrangeChildren() override
        {
            const auto area = localBounds();
            arrangeChild(titleBar, {0, 0, area.w, titleHeight});
            arrangeChild(contentPanel, {0, titleHeight, area.w, std::max(0.0f, area.h - titleHeight)});
        }

        /// Horizontal margin reserved on each side of the title during measurement.
        static constexpr float titleInset = 16;
        /// Title bar height and content origin offset in canvas units.
        static constexpr float titleHeight = 42;
        static constexpr float closeSize = 30; ///< Square hit area in canvas units.
        static constexpr float closeInset = (titleHeight - closeSize) / 2; ///< Match the vertical margins.
        // Construct the bar before its label. Internal children reject direct destruction.
        Panel& titleBar;     ///< Borrowed top panel owned by this window.
        Label& titleLabel;   ///< Borrowed caption owned by the title bar.
        Panel& contentPanel; ///< Borrowed child that anchors application content below the bar.
        Button* closeButton = nullptr; ///< Optional button owned by the title bar.
        Events::Connection closeConnection; ///< Disconnect before the base widget releases the title bar.
        SDL_FPoint grabPoint = {}; ///< Title-bar coordinates, meaningful only during capture.
        Events::Connection dragStart; ///< Direct press listener for movable windows.
        Events::Connection dragMove; ///< Track motion even beyond the title bar during capture.
        Events::Connection dragEnd; ///< Include the final release position before capture ends.
    };
}
