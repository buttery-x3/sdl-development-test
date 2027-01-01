/**
 * @file
 * @brief Text buttons with pointer feedback and click notifications.
 * @ingroup ui
 */
#pragma once

#include "Label.hpp"
#include "Panel.hpp"

// The canvas tracks interaction state. A button turns a completed press into a click notification.
namespace UI
{
    /**
     * @brief Panel that emits clicked on a left press and release inside.
     * @ingroup ui
     *
     * Subscribe to clicked for the listening object's lifetime.
     * The button handles capture, hover feedback and cancellation internally.
     * @code
     * auto& button = column.createChild<UI::Button>({
     *     .layout = {
     *         .size = {.width = UI::Dimension::fixed(228), .height = UI::Dimension::fixed(36)}
     *     },
     *     .text = {.value = "Reset"}
     * });
     * button.clicked.subscribe(*this, &Editor::resetEmitter);
     * @endcode
     */
    class Button : public Panel
    {
    public:
        /// @param type Expose completed clicks and the normal button state methods.
        static void reflect(Reflection::Builder<Button>& type)
        {
            type.name("Button");
            type.base<Panel>();
            type.signal("clicked", &Button::clicked);
            type.action("setEnabled", &Button::setEnabled);
            type.action("setSelected", &Button::setSelected);
        }

        /// Initial layout, caption and appearance.
        struct Options
        {
            /// Shared settings. Click and Tab focus by default. Padding follows the button style.
            WidgetOptions widget = {};
            LayoutOptions layout = {}; ///< Size, position, padding and parent measurement.
            TextOptions text = {}; ///< Caption. A local text style takes precedence over the button style.
            /// Replace the theme's button style for this widget only.
            std::optional<ButtonStyle> style = {};
            bool enabled = true;        ///< Allow activation initially.
            bool selected = false;      ///< Persistent visual state, independent of presses.
        };

        /**
         * @brief Build a button with a centred, non-interactive label.
         * @param selected Effective theme supplied by the parent or canvas.
         * @param options Initial button settings.
         * @throws std::runtime_error If creation of the caption fails.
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
            : Panel(selected, options.widget, options.layout,
                    {.focusPolicy = FocusPolicy::Interaction, .padding = appearance.padding}, appearance.normal),
              style(appearance), enabled(options.enabled), selectedState(options.selected),
              label(createChild<Label>({
                  .widget = {.name = "Caption"},
                  .layout = {
                      .size = {.width = Dimension::dynamic(), .height = Dimension::dynamic()},
                      .position = Position::aligned({.anchor = Point::Middle, .alignment = Point::Middle})
                  },
                  .text = {
                      .value = options.text.value,
                      .style = options.text.resolve(selected->textDefaults(
                          selected->button.textStyle, appearance.textStyle)),
                      .engine = options.text.engine
                  }
              }))
        {
            refreshColour();
        }

    public:
        /// Connect a callback taking Button& to receive successful activations.
        Events::Signal<Button&> clicked;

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
