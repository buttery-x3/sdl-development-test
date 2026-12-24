/**
 * @file
 * @brief An in-app panel with a title bar and a separate content area.
 * @ingroup ui
 */
#pragma once

#include "Label.hpp"
#include "Panel.hpp"

namespace UI
{
    /**
     * @brief An in-app panel with a title bar and a separate content area.
     * @ingroup ui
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
            /// Allow destroy() on this widget. Parent destruction always removes it.
            bool allowDirectDestruction = true;
            /// Null-terminated UTF-8 title copied into the title label.
            const char* title;
            /// Borrowed text engine that must outlive the window.
            TTF_TextEngine* engine;
            /// Borrowed title font that must outlive the window.
            TTF_Font* font;
        };

    protected:
        /**
         * @brief Build a title bar and transparent content panel from the initial bounds.
         * @param options Geometry, title and shared text resources.
         * @see valid()
         */
        explicit Window(Options options)
            : Panel({.name = options.name, .bounds = options.bounds,
                     .allowDirectDestruction = options.allowDirectDestruction}),
              titleBar(createChild<Panel>({
                  .name = "TitleBar",
                  .bounds = {0, 0, bounds.w, titleHeight},
                  .allowDirectDestruction = false,
                  .background = {39, 66, 106, 255}
              })),
              titleLabel(titleBar.createChild<Label>({
                  .name = "Title",
                  .bounds = {16, 8, bounds.w - 32, titleHeight - 16},
                  .allowDirectDestruction = false,
                  .engine = options.engine,
                  .font = options.font,
                  .text = options.title
              })),
              contentPanel(createChild<Panel>({
                  .name = "Content",
                  .bounds = {0, titleHeight, bounds.w, bounds.h - titleHeight},
                  .allowDirectDestruction = false,
                  .background = {0, 0, 0, 0}
              })) {}

    public:
        /**
         * @brief Access the panel beneath the title bar.
         * @return Borrowed panel owned by this window. Child coordinates start below the title.
         */
        Panel& content() { return contentPanel; }

        /**
         * @brief Check title creation.
         * @return True when the title label has a text object.
         */
        bool valid() const { return titleLabel.valid(); }

    private:
        /// Title bar height and content origin offset in canvas units.
        static constexpr float titleHeight = 42;
        // Construct the bar before its label. All three children reject direct destruction.
        Panel& titleBar;     ///< Borrowed top panel owned by this window.
        Label& titleLabel;   ///< Borrowed caption owned by the title bar.
        Panel& contentPanel; ///< Borrowed child that anchors application content below the bar.
    };
}
