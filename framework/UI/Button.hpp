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
            /// Requested dimensions in canvas units for fixed axes only.
            Size size = {};
            /// Default inside top left. A container parent overrides both positioning modes.
            Positioning position = {};
            /// Choose fixed, dynamic or stretch sizing and limits independently per axis.
            Sizing sizing = {};
            /// Replace the inherited theme for this widget and its descendants.
            std::optional<Theme> theme = {};
            /// False excludes this widget from ordinary parent measurement. Containers ignore this flag.
            bool affectsParentSize = true;
            /// Allow destroy() on this widget. Parent destruction always removes it.
            bool allowDirectDestruction = true;
            /// Ways to acquire keyboard focus. Explicit focus is allowed for every policy except None.
            FocusPolicy focusPolicy = FocusPolicy::Interaction;
            const char* text;           ///< UTF-8 caption copied during construction.
            /// Borrowed engine for the caption, defaulting to the shared renderer's engine.
            TTF_TextEngine* engine = Graphics::textEngine();
            /// Replace the theme's button style for this widget only.
            std::optional<ButtonStyle> style = {};
            /// Override the style's caption insets, including during dynamic measurement.
            std::optional<Padding> padding = {};
            /// Override the caption style independently of the interaction colours.
            TextStyle textStyle = {};
            /// Optional borrowed override for the style's font only.
            TTF_Font* font = nullptr;
            bool enabled = true;        ///< Allow activation initially.
            bool selected = false;      ///< Persistent visual state, independent of presses.
        };

        /**
         * @brief Build a button with a centred, non-interactive label.
         * @param selected Effective theme supplied by the parent or canvas.
         * @param options Initial button settings.
         * @see valid()
         */
        Button(ThemeHandle selected, const Options& options)
            : Button(selected, options, options.style.value_or(selected->button)) {}

    private:
        /**
         * @brief Apply local overrides before creating internal widgets.
         * @param selected Theme passed on to descendants.
         * @param options Instance settings including any text and padding overrides.
         * @param appearance Local button style or the one selected by the theme.
         */
        Button(ThemeHandle selected, const Options& options, const ButtonStyle& appearance)
            : Panel(selected, {.name = options.name, .size = options.size, .position = options.position,
                     .sizing = options.sizing, .padding = options.padding.value_or(appearance.padding),
                     .affectsParentSize = options.affectsParentSize,
                     .allowDirectDestruction = options.allowDirectDestruction,
                     .focusPolicy = options.focusPolicy}),
              style(appearance), enabled(options.enabled), selectedState(options.selected),
              label(createChild<Label>({
                  .name = "Caption",
                  .position = align(Point::Middle),
                  .sizing = {.width = SizeMode::Dynamic, .height = SizeMode::Dynamic},
                  .allowDirectDestruction = false,
                  .engine = options.engine,
                  .textStyle = options.textStyle.orDefault(
                      appearance.textStyle.orDefault(selected->button.textStyle)),
                  .font = options.font, .text = options.text
              }))
        {
            refreshColour();
        }

    public:
        /// Connect a callback taking Button& to receive successful activations.
        Events::Signal<Button&> clicked;

        /// @return True when the caption's text object was created.
        bool valid() const { return label.valid(); }

        /**
         * @brief Replace the centred caption without rebuilding the button.
         * @param text Null-terminated UTF-8 copied by the label.
         * @return Whether the caption accepted the new text.
         */
        bool setText(const char* text) { return label.setText(text); }

        /// @return True when a new press can activate the button.
        bool isEnabled() const { return enabled; }

        /// @return Whether the owner has marked this button as selected.
        bool isSelected() const { return selectedState; }

        /**
         * @brief Reflect persistent application state without emitting clicked.
         * @param value True to use selected colours. Clicks never toggle this automatically.
         */
        void setSelected(bool value)
        {
            if (selectedState == value)
                return;
            selectedState = value;
            refreshColour();
        }

        /**
         * @brief Allow or suppress activation while retaining normal hit testing.
         * @param value False cancels a pending click, even if re-enabled before release.
         */
        void setEnabled(bool value)
        {
            enabled = value;
            if (!enabled)
            {
                pressed = false;
                clearFocus();
            }
            refreshColour();
        }

    private:
        /// @return Whether this button is enabled for keyboard focus.
        bool acceptsFocus() const override { return enabled; }

        /// Disabled and active presses take precedence. Selection survives both.
        void refreshColour()
        {
            if (!enabled)
                background = style.disabled;
            else if (pressed && isHovered())
                background = style.pressed;
            else if (selectedState)
                background = isHovered() ? style.selectedHovered : style.selected;
            else
                background = isHovered() ? style.hovered : style.normal;
        }

        /// Restore pressed feedback when a captured pointer returns inside.
        void onPointerEnter(InteractionEvent&) override { refreshColour(); }
        /// Remove hover feedback without cancelling a press that could return inside.
        void onPointerLeave(InteractionEvent&) override { refreshColour(); }

        /**
         * @brief Begin a possible click only after acquiring left-button capture.
         * @param event Direct press on this button.
         */
        void onPointerDown(PointerEvent& event) override
        {
            if (enabled && event.pointer.button == SDL_BUTTON_LEFT && event.capturePointer())
            {
                event.consume();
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
            if (event.pointer.button != SDL_BUTTON_LEFT || !hasPointerCapture())
                return;

            event.consume();
            const bool activate = pressed && enabled && isHovered();
            event.releasePointer();
            pressed = false;
            refreshColour();
            // Call application code only after restoring the resting state.
            if (activate)
                clicked.emit(*this);
        }

        /// Clear the interrupted press without activating the button.
        void onPointerCaptureCancelled(InteractionEvent&) override
        {
            pressed = false;
            refreshColour();
        }

        ButtonStyle style; ///< Local state colours.
        bool enabled; ///< Controls activation independently of hit testing.
        bool selectedState; ///< Owner-controlled selection, retained while disabled.
        bool pressed = false; ///< Pending click, cleared on disable even if capture continues.
        Label& label; ///< Borrowed caption owned by this button and protected from direct removal.
    };
}
