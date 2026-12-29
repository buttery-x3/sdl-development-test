/**
 * @file
 * @brief Temporary comparison of live and submit-only number editing.
 * @ingroup sandbox
 */
#pragma once

#include "PropertyRow.hpp"
#include "../framework/UI/NumberInput.hpp"
#include "../framework/UI/Window.hpp"
#include "../framework/World/Sprite.hpp"

/**
 * @brief Adjust the existing sparks independently of selection. Closing retires the whole demo.
 * @ingroup sandbox
 */
class NumberInputDemo : public UI::Window
{
public:
    using Window::Window;

    /**
     * @brief Build the comparison once after attaching the window to the canvas.
     * @param orange Target for previewed scaling and submitted opacity.
     * @param blue Target for submitted scaling.
	 * @param orangeRotationSpeed Application-owned speed in degrees per second.
     * @return Whether every row has a usable display.
     */
    bool populate(Framework::Sprite& orange, Framework::Sprite& blue, double& orangeRotationSpeed)
    {
        auto& column = content().createChild<UI::Container>({
            .widget = {.layout = {.size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()}}},
            .spacing = 10
        });
        const auto orangeHandle = orange.handle<Framework::Sprite>();
        const auto blueHandle = blue.handle<Framework::Sprite>();
        const Framework::NumericSettings scale{
            .limits = {.minimum = 0.1, .maximum = 12}, .step = 0.25, .precision = 2
        };
        const UI::WidgetOptions control{
            .layout = {.size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::fixed(32)}}
        };

        auto& live = row(column, "Orange  /  Live preview", "Scale").createChild<UI::NumberInput<float>>({
            .widget = control, .value = orange.transform.scale.x, .numeric = scale, .suffix = "×"
        });
        preview = live.changed.connect([orangeHandle](auto& field) {
            if (auto* sprite = orangeHandle.get())
            {
                const float size = field.draftValue().value();
                sprite->transform.scale = {size, size};
            }
        });
        restore = live.cancelled.connect([orangeHandle](auto& field) {
            if (auto* sprite = orangeHandle.get())
                sprite->transform.scale = {field.value(), field.value()};
        });

        auto& deferred = row(column, "Blue  /  On submit", "Scale").createChild<UI::NumberInput<double>>({
            .widget = control, .value = blue.transform.scale.x, .numeric = scale, .suffix = "×"
        });
        resizeBlue = deferred.submitted.connect([blueHandle](auto& field) {
            if (auto* sprite = blueHandle.get())
            {
                const float size = static_cast<float>(field.value());
                sprite->transform.scale = {size, size};
            }
        });

        auto& alpha = row(column, "Orange  /  On submit", "Opacity").createChild<UI::NumberInput<int>>({
            .widget = control, .value = orange.appearance.colour.a,
            .numeric = {.limits = {.minimum = 0, .maximum = 255}, .step = 1},
            .suffix = "/ 255"
        });
        opacity = alpha.submitted.connect([orangeHandle](auto& field) {
            if (auto* sprite = orangeHandle.get())
                sprite->appearance.colour.a = static_cast<Uint8>(field.value());
        });

		auto& speed = row(column, "Orange / On Submit", "Rotation").createChild<UI::NumberInput<double>>({
			.widget = control,
			.value = orangeRotationSpeed,
			.numeric = {.step = 15, .precision = 2},
			.suffix = "°/s"
		});
		rotationSpeedConnectionChanged = speed.changed.connect(
			[&orangeRotationSpeed](auto& field)
			{
				orangeRotationSpeed = field.draftValue().value();
			}
		);
		rotationSpeedConnectionCancelled = speed.cancelled.connect(
			[&orangeRotationSpeed](auto& field)
			{
				orangeRotationSpeed = field.draftValue().value();
			}
		);

        auto& hint = column.createChild<UI::Label>({
            .widget = {.layout = {.size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()}}},
            .text = {.value = "Enter to apply   ·   Esc to revert", .style = AppStyles::caption()}
        });
        return valid() && rowsValid && live.valid() && deferred.valid() && alpha.valid() && speed.valid() && hint.valid();
    }

private:
    /**
     * @param column Window-owned vertical stack.
     * @param heading Target and preview policy.
     * @param caption Label beside the control.
     * @return Borrowed control panel for the new property row.
     */
    UI::Panel& row(UI::Container& column, const char* heading, const char* caption)
    {
        const UI::SizeRequest size{.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()};
        auto& title = column.createChild<UI::Label>({
            .widget = {.layout = {.size = size}},
            .text = {.value = heading, .style = AppStyles::section()}
        });
        auto& property = column.createChild<PropertyRow>({
            .widget = {.layout = {.size = size}}, .caption = caption
        });
        rowsValid = rowsValid && title.valid() && property.valid();
        return property.content();
    }

    bool rowsValid = true; ///< Captions and section headings constructed successfully.
    Events::Connection preview; ///< Apply valid orange scale drafts until the window closes.
    Events::Connection restore; ///< Undo the preview on cancellation or invalid submission.
    Events::Connection resizeBlue; ///< Apply blue scale only on submission.
    Events::Connection opacity; ///< Apply the integer channel only on submission.
	Events::Connection rotationSpeedConnectionChanged; ///< Apply orange rotation speed on input value change.
	Events::Connection rotationSpeedConnectionCancelled; ///< Apply orange rotation speed on input cancel.
};
