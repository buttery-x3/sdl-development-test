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
     * @brief Background colours for button states.
     * @ingroup ui
     */
    struct ButtonStyle
    {
        SDL_Color normal   = {39, 66, 106, 255};  ///< Idle.
        SDL_Color hovered  = {55, 90, 140, 255};  ///< Pointer inside.
        SDL_Color pressed  = {25, 45, 75, 255};   ///< Left button held inside.
        SDL_Color disabled = {55, 60, 70, 255};   ///< Activation disabled.
    };

    /**
     * @brief Panel that emits clicked on a left press and release inside.
     * @ingroup ui
     *
     * Connect application actions to clicked and keep the connection alive.
     * The button handles capture, hover feedback and cancellation internally.
     * @code
     * auto& button = column.createChild<UI::Button>({
     *     .size = {228, 36}, .text = "Reset"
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
            /// Requested dimensions in canvas units. Dynamic axes ignore the corresponding value.
            Size size = {};
            /// Default inside top left. A container parent overrides both positioning modes.
            Positioning position = {};
            /// Select fixed or dynamic dimensions and apply independent limits.
            Sizing sizing = {};
            /// Inset the caption and inside-aligned children. Dynamic size includes these margins.
            Padding padding = UI::padding(16, 5);
            /// False excludes this widget from ordinary parent measurement. Containers ignore this flag.
            bool affectsParentSize = true;
            /// Allow destroy() on this widget. Parent destruction always removes it.
            bool allowDirectDestruction = true;
            const char* text;           ///< UTF-8 caption copied during construction.
            /// Borrowed engine for the caption, defaulting to the shared renderer's engine.
            TTF_TextEngine* engine = Graphics::textEngine();
            /// Caption appearance, independent of the background state colours.
            TextStyle textStyle = typography().button;
            /// Optional borrowed override for the style's font only.
            TTF_Font* font = nullptr;
            ButtonStyle style = {};     ///< Per-button copy of the state colours.
            bool enabled = true;        ///< Allow activation initially.
        };

        /**
         * @brief Build a button with a centred, non-interactive label.
         * @param options Initial button settings.
         * @see valid()
         */
        explicit Button(Options options)
            : Panel({.name = options.name, .size = options.size, .position = options.position,
                     .sizing = options.sizing, .padding = options.padding,
                     .affectsParentSize = options.affectsParentSize,
                     .allowDirectDestruction = options.allowDirectDestruction}),
              style(options.style), enabled(options.enabled),
              label(createChild<Label>({
                  .name = "Caption",
                  .position = align(Point::Middle),
                  .sizing = {.width = SizeMode::Dynamic, .height = SizeMode::Dynamic},
                  .allowDirectDestruction = false,
                  .engine = options.engine,
                  .textStyle = options.textStyle,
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

        ButtonStyle style; ///< Local state colours.
        bool enabled; ///< Controls activation independently of hit testing.
        bool pressed = false; ///< Pending click, cleared on disable even if capture continues.
        Label& label; ///< Borrowed caption owned by this button and protected from direct removal.
    };
}
