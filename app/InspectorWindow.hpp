/**
 * @file
 * @brief Read-only properties of the selected composition object.
 * @ingroup sandbox
 */
#pragma once

#include "PropertyRow.hpp"
#include "Selection.hpp"
#include "../framework/UI/Window.hpp"
#include "../framework/World/Sprite.hpp"
#include <cstdio>
#include <optional>
#include <string>

/**
 * @brief Sample the selected object's live properties after animation and before rendering.
 * @ingroup sandbox
 * The canvas owns the window. No inspected object is retained between refreshes.
 */
class InspectorWindow : public UI::Window
{
public:
    /**
     * @brief Create the frame. App calls refresh() after attachment to the canvas.
     * @param selected Effective canvas theme.
     * @param options Initial window placement, title and behaviour.
     */
    InspectorWindow(UI::ThemeHandle selected, const Options& options) : Window(selected, options) {}

    /**
     * @brief Reuse the current rows while the same kinds of properties apply.
     * @param selection Shared editor selection, resolved for this call only.
     * @return False if the column or any displayed text could not be updated.
     */
    bool refresh(const Selection& selection)
    {
        const auto* object = selection.get();
        const auto* spatial = dynamic_cast<const Framework::Object2D*>(object);
        const auto* visual = dynamic_cast<const Framework::Visual2D*>(object);
        const auto required = visual ? Sections::Visual : spatial ? Sections::Transform :
                              object ? Sections::Object : Sections::Empty;
        if (required != sections)
        {
            if (!buildColumn(required))
                return false;
            sections = required;
        }
        if (!object)
            return true;

        const char* type = dynamic_cast<const Framework::Sprite*>(object) ? "Sprite" :
                           visual ? "Visual2D" : spatial ? "Object2D" : "Object";
        if (!fields.name.set(object->name.empty() ? "(unnamed)" : object->name.c_str()) ||
            !fields.type.set(type))
            return false;

        if (spatial)
        {
            const auto& t = spatial->transform;
            if (!fields.x.number(t.position.x) || !fields.y.number(t.position.y) ||
                !fields.rotation.number(t.rotation, "%.2f°") ||
                !fields.scaleX.number(t.scale.x) || !fields.scaleY.number(t.scale.y))
                return false;
        }
        return !visual || (fields.depth.number(visual->zIndex(), "%.0f") &&
                           fields.visible.set(visual->visible ? "True" : "False"));
    }

private:
    /// Each level adds its properties to the previous levels.
    enum class Sections { Empty, Object, Transform, Visual };

    /// Cache one readout. A field always receives the same type and numeric format.
    struct Readout
    {
        UI::Label* label = nullptr; ///< Borrowed from the current column when this field applies.
        std::string displayed; ///< Last successful text, initially the empty label.
        std::optional<double> previous; ///< Last numeric sample successfully displayed.

        /**
         * @brief Skip SDL text updates when the displayed string is unchanged.
         * @param text Null-terminated UTF-8 value.
         * @return True if the label already shows this text or accepted it.
         */
        bool set(const char* text)
        {
            if (displayed == text)
                return true;
            if (!label->setText(text))
                return false;
            displayed = text;
            return true;
        }

        /**
         * @brief Skip formatting unchanged numbers and compare rounded text before updating SDL.
         * @param value Current transform component or integer depth.
         * @param format Fixed printf format for one double, including any unit.
         * @return Whether the displayed value is current.
         */
        bool number(double value, const char* format = "%.2f")
        {
            if (previous == value)
                return true;
            char buffer[64];
            const int length = std::snprintf(buffer, sizeof buffer, format, value);
            if (length < 0 || length >= static_cast<int>(sizeof buffer) || !set(buffer))
                return false;
            previous = value;
            return true;
        }
    };

    /// All borrowed labels and their caches are discarded together when the column changes.
    struct Fields
    {
        Readout name; ///< Display name or an unnamed placeholder.
        Readout type; ///< Most specific object type recognised by the inspector.
        Readout x; ///< Horizontal world position.
        Readout y; ///< Vertical world position.
        Readout rotation; ///< Clockwise angle in degrees.
        Readout scaleX; ///< Horizontal scale multiplier.
        Readout scaleY; ///< Vertical scale multiplier.
        Readout depth; ///< Visual draw priority.
        Readout visible; ///< Whether drawing is enabled for this visual.
    };

    /**
     * @brief Replace only the property column. The canvas sweeps the old tree at EndFrame.
     * @param required Deepest applicable property section, or Empty for the placeholder.
     * @return Whether every caption and readout was created successfully.
     */
    bool buildColumn(Sections required)
    {
        if (column && !column->destroy())
            return false;
        sections.reset();
        fields = {};
        column = &content().createChild<UI::Container>({
            .name = "Properties",
            .sizing = {.width = UI::SizeMode::Stretch, .height = UI::SizeMode::Dynamic},
            .spacing = 6
        });
        if (required == Sections::Empty)
            return heading("No object selected");

        if (!heading("Object") || !row("Name", fields.name) || !row("Type", fields.type))
            return false;
        if (required == Sections::Object)
            return true;

        if (!heading("Transform", 6) || !row("Position X", fields.x) || !row("Position Y", fields.y) ||
            !row("Rotation", fields.rotation) || !row("Scale X", fields.scaleX) || !row("Scale Y", fields.scaleY))
            return false;
        if (required == Sections::Transform)
            return true;

        return heading("Visual", 6) && row("Z-index", fields.depth) && row("Visible", fields.visible);
    }

    /**
     * @brief Add a section heading or empty-selection message.
     * @param text UTF-8 heading copied into a label.
     * @param gap Extra space above subsequent sections in canvas units.
     * @return Whether the label was created successfully.
     */
    bool heading(const char* text, float gap = 0)
    {
        return column->createChild<UI::Label>({
            .name = text,
            .sizing = {.width = UI::SizeMode::Stretch, .height = UI::SizeMode::Dynamic},
            .padding = {0, gap, 0, 2},
            .allowDirectDestruction = false,
            .textStyle = AppStyles::section(),
            .text = text
        }).valid();
    }

    /**
     * @brief Put a read-only label into the row's control area.
     * @param caption Property name shown on the left.
     * @param field Receives a borrowed label for this column's lifetime.
     * @return Whether both labels are usable.
     */
    bool row(const char* caption, Readout& field)
    {
        auto& property = column->createChild<PropertyRow>({.caption = caption});
        field.label = &property.content().createChild<UI::Label>({
            .name = "Value",
            .sizing = {.width = UI::SizeMode::Stretch, .height = UI::SizeMode::Dynamic},
            .allowDirectDestruction = false,
            .text = ""
        });
        return property.valid() && field.label->valid();
    }

    UI::Container* column = nullptr; ///< Content-owned branch replaced when the section set changes.
    std::optional<Sections> sections; ///< Engaged only after a complete column build.
    Fields fields; ///< Readouts valid only for the current column.
};
