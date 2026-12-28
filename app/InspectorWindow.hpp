/**
 * @file
 * @brief Edit the selected object's name and display its other live properties.
 * @ingroup sandbox
 */
#pragma once

#include "PropertyRow.hpp"
#include "Selection.hpp"
#include "../framework/UI/TextInput.hpp"
#include "../framework/UI/Window.hpp"
#include "../framework/World/Sprite.hpp"
#include <cstdio>
#include <optional>
#include <string>

/**
 * @brief Sample the selected object's live properties after animation and before rendering.
 * @ingroup sandbox
 * The canvas owns the window. A non-owning handle identifies the object whose name seeded the draft.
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
     * A selection change ends editing before rebinding the field. External renames
     * refresh an idle field, while a focused draft stays intact until submitted or cancelled.
     * @param selection Shared editor selection, resolved for this call only.
     * @return False if the column or any displayed text could not be updated.
     */
    bool refresh(const Selection& selection)
    {
        const auto* object = selection.get();
        // Programmatic selection changes can bypass the viewport's normal click focus transfer.
        if (fields.name && fields.name->hasFocus() && fields.nameSource.get() != object)
            fields.name->clearFocus();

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
        const bool newSource = fields.nameSource.get() != object;
        if (newSource || (!fields.name->hasFocus() && fields.name->text() != object->name))
        {
            if (!fields.name->setText(object->name))
                return false;
            fields.nameSource = object->handle();
        }
        if (!fields.type.set(type))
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
        Events::Connection gained; ///< Highlight the control panel while its value has focus.
        Events::Connection lost; ///< Restore the idle background on focus loss.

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
        UI::TextInput* name = nullptr; ///< Borrowed editable field owned by the Name row.
        Framework::ObjectHandle<> nameSource; ///< Non-owning target that supplied the current draft.
        Events::Connection submitted; ///< Disconnects the rename handler when the column is replaced.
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
            .widget = {
                .name = "Properties",
                .layout = {
                    .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()}
                }
            },
            .spacing = 6
        });
        if (required == Sections::Empty)
            return heading("No object selected");

        if (!heading("Object") || !nameRow() || !row("Type", fields.type))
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
            .widget = {
                .name = text,
                .layout = {
                    .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()},
                    .padding = UI::Padding::edges({.top = gap, .bottom = 2})
                },
                .allowDirectDestruction = false
            },
            .textStyle = AppStyles::section(),
            .text = text
        }).valid();
    }

    /**
     * @brief Rename the object that supplied the draft, even if selection has since changed.
     * @param input Name field submitting on Enter or focus loss. Retired objects are ignored.
     */
    void submitName(UI::TextInput& input)
    {
        if (auto* object = fields.nameSource.get())
            object->name = input.text();
    }

    /**
     * @brief Create the editor and connect accepted drafts to the world object.
     * @return Whether the caption and text input are ready.
     */
    bool nameRow()
    {
        auto& row = createRow("Name");
        auto& input = row.content().createChild<UI::TextInput>({
            .widget = {
                .name = "NameInput",
                .layout = {
                    .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()}
                },
                .allowDirectDestruction = false
            },
            .submitPolicy = UI::SubmitPolicy::EnterOrFocusLost
        });
        fields.name = &input;
        fields.submitted = input.submitted.connect(this, &InspectorWindow::submitName);
        return row.valid() && input.valid();
    }

    /**
     * @brief Add a protected row that fills the column width and measures its content vertically.
     * @param caption Property name copied into the row and its caption.
     * @return Borrowed row owned by the current column.
     */
    PropertyRow& createRow(const char* caption)
    {
        return column->createChild<PropertyRow>({
            .widget = {
                .name = caption,
                .layout = {
                    .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()}
                },
                .allowDirectDestruction = false
            },
            .caption = caption
        });
    }

    /**
     * @brief Put a read-only label into the row's control area.
     * @param caption Property name shown on the left.
     * @param field Receives a borrowed label for this column's lifetime.
     * @return Whether both labels are usable.
     */
    bool row(const char* caption, Readout& field)
    {
        auto& property = createRow(caption);
        auto& area = property.content();
        field.label = &area.createChild<UI::Label>({
            .widget = {
                .name = "Value",
                .layout = {
                    .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()}
                },
                .focusPolicy = UI::FocusPolicy::Interaction,
                .allowDirectDestruction = false
            },
            .text = ""
        });
        // The panel owns the label. The readout disconnects before either is swept.
        field.gained = field.label->interaction().focusGained.connect([&area](UI::InteractionEvent&) {
            area.background = {38, 98, 157, 255};
        });
        field.lost = field.label->interaction().focusLost.connect([&area](UI::InteractionEvent&) {
            area.background = {0, 0, 0, 0};
        });
        return property.valid() && field.label->valid();
    }

    UI::Container* column = nullptr; ///< Content-owned branch replaced when the section set changes.
    std::optional<Sections> sections; ///< Engaged only after a complete column build.
    Fields fields; ///< Readouts valid only for the current column.
};
