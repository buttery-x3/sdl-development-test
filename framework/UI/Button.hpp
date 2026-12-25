/**
 * @file
 * @brief Text buttons with pointer feedback and click notifications.
 * @ingroup ui
 */
#pragma once

#include "Label.hpp"
#include "Panel.hpp"

namespace UI
{
    /**
     * @brief Background colours and padding for naturally sized buttons.
     * @ingroup ui
     */
    struct ButtonStyle
    {
        SDL_Color normal   = {39, 66, 106, 255};  ///< Idle.
        SDL_Color hovered  = {55, 90, 140, 255};  ///< Pointer inside.
        SDL_Color pressed  = {25, 45, 75, 255};   ///< Left button held inside.
        SDL_Color disabled = {55, 60, 70, 255};   ///< Activation disabled.
        SDL_FPoint padding = {16, 5}; ///< Space on each horizontal and vertical side of a dynamic caption.
    };

    /**
     * @brief Panel that emits clicked on a left press and release inside.
     * @ingroup ui
     *
     * Connect application actions to clicked and keep the connection alive.
     * The button handles capture, hover feedback and cancellation internally.
     * @code
     * auto& button = column.createChild<UI::Button>({
     *     .bounds = {0, 0, 228, 36}, .text = "Reset", .engine = engine, .font = font
     * });
     * resetConnection = button.clicked.connect(this, &Editor::resetEmitter);
     * @endcode
     */
    class Button : public Panel
    {
    public:
        /// Initial layout, caption and appearance.
        struct Options
        {
            std::string_view name = {}; ///< Optional diagnostic name.
            SDL_FRect bounds;           ///< Rectangle relative to the parent.
            /// Anchor on this widget and alignment on its parent. Omitted fields follow parent defaults.
            Placement placement = {};
            /// Select fixed or dynamic dimensions and apply independent limits.
            Sizing sizing = {};
            /// False excludes this widget from parent sizing and container slots.
            bool affectsParentSize = true;
            /// Allow destroy() on this widget. Parent destruction always removes it.
            bool allowDirectDestruction = true;
            const char* text;           ///< UTF-8 caption copied during construction.
            TTF_TextEngine* engine;     ///< Borrowed engine that must outlive the button.
            TTF_Font* font;             ///< Borrowed font that must outlive the button.
            ButtonStyle style = {};     ///< Per-button copy of the state colours.
            bool enabled = true;        ///< Allow activation initially.
        };

        /**
         * @brief Build a button with a centred, non-interactive label.
         * @param options Initial button settings.
         * @see valid()
         */
        explicit Button(Options options)
            : Panel({.name = options.name, .bounds = options.bounds, .placement = options.placement,
                     .sizing = options.sizing, .affectsParentSize = options.affectsParentSize,
                     .allowDirectDestruction = options.allowDirectDestruction}),
              style(options.style), enabled(options.enabled),
              label(createChild<Label>({
                  .name = "Caption", .bounds = {},
                  .placement = {.anchor = Point::Middle, .alignment = inside(Point::Middle)},
                  .sizing = {.width = SizeMode::Dynamic, .height = SizeMode::Dynamic},
                  .allowDirectDestruction = false,
                  .engine = options.engine,
                  .font = options.font, .text = options.text
              }))
        {
            refreshColour();
        }

        /// Connect a callback taking Button& to receive successful activations.
        Events::Signal<Button&> clicked;

        /// @return True when the caption's text object was created.
        bool valid() const { return label.valid(); }

        /// @return True when a new press can activate the button.
        bool isEnabled() const { return enabled; }

        /**
         * @brief Allow or suppress activation while retaining normal hit testing.
         * @param value False cancels a pending click, even if re-enabled before release.
         */
        void setEnabled(bool value)
        {
            enabled = value;
            if (!enabled)
                pressed = false;
            refreshColour();
        }

    private:
        /// @return Space for the centred caption with padding, or larger participating children.
        Size measure() const override
        {
            const auto caption = label.desiredSize();
            const auto children = Widget::measure();
            return {std::max(children.width, caption.width + 2 * style.padding.x),
                    std::max(children.height, caption.height + 2 * style.padding.y)};
        }

        /// Resolve the fill from enabled, hover and press state. Disabled takes precedence.
        void refreshColour()
        {
            if (!enabled)
                background = style.disabled;
            else if (!isHovered())
                background = style.normal;
            else
                background = pressed ? style.pressed : style.hovered;
        }

        /// Restore pressed feedback when a captured pointer returns inside.
        void onPointerEnter(PointerEvent&) override { refreshColour(); }
        /// Remove hover feedback without cancelling a press that could return inside.
        void onPointerLeave(PointerEvent&) override { refreshColour(); }

        /**
         * @brief Begin a possible click only after acquiring left-button capture.
         * @param event Direct press on this button.
         */
        void onPointerDown(PointerEvent& event) override
        {
            if (enabled && event.button == SDL_BUTTON_LEFT && event.capturePointer())
            {
                pressed = true;
                refreshColour();
            }
        }

        /**
         * @brief Finish a captured press and emit clicked only for a valid release inside.
         * @param event Release routed to this button, possibly outside its bounds.
         * @note Capture and pressed state are cleared before application listeners run.
         */
        void onPointerUp(PointerEvent& event) override
        {
            if (event.button != SDL_BUTTON_LEFT || !hasPointerCapture())
                return;

            const bool activate = pressed && enabled && isHovered();
            event.releasePointer();
            pressed = false;
            refreshColour();
            // Call application code only after restoring the resting state.
            if (activate)
                clicked.emit(*this);
        }

        /// Clear the interrupted press without activating the button.
        void onPointerCancel(PointerEvent&) override
        {
            pressed = false;
            refreshColour();
        }

        ButtonStyle style; ///< Local state colours and caption padding.
        bool enabled; ///< Controls activation independently of hit testing.
        bool pressed = false; ///< Pending click, cleared on disable even if capture continues.
        Label& label; ///< Borrowed caption owned by this button and protected from direct removal.
    };
}
