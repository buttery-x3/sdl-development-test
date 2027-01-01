/**
 * @file
 * @brief Caption and control layout for editor properties.
 * @ingroup app_properties
 */
#pragma once

#include "../Styling/Styles.hpp"
#include "../../../framework/UI/Container.hpp"
#include "../../../framework/UI/Label.hpp"
#include "../../../framework/UI/Panel.hpp"

// Caption and control layout for editor properties.
namespace Editor
{
    /**
     * @brief Align a fixed caption column with a flexible area for any editor control.
     * @ingroup app_properties
     * @code
     * auto& row = column.createChild<Editor::PropertyRow>({
     *     .layout = {
     *         .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()}
     *     },
     *     .caption = "Name"
     * });
     * row.content().createChild<UI::Label>({.text = {.value = "Orange Spark"}});
     * @endcode
     */
    class PropertyRow : public UI::Container
    {
    public:
        /// Settings shared by rows in a vertical inspector column.
        struct Options
        {
            UI::WidgetOptions widget = {}; ///< Shared widget policies.
            UI::LayoutOptions layout = {}; ///< Size, position, padding and parent measurement.
            const char* caption; ///< UTF-8 property name copied during construction.
        };

        /**
         * @brief Place the caption and control side by side in the supplied row bounds.
         * @param context Parent and effective theme supplied by the widget tree.
         * @param options Caption and shared widget settings.
         */
        PropertyRow(const UI::WidgetContext& context, const Options& options)
            : Container(context, {
                  .widget = options.widget, .layout = options.layout,
                  .direction = UI::Direction::Horizontal,
                  .spacing = 8,
                  .childAlignment = UI::CrossAlignment::Middle
              }),
              area(buildRow(options)) {}

        /// @return The row-owned panel into which the caller places its control.
        UI::Panel& content() { return area; }

    private:
        /**
         * @brief Create the caption first so it precedes the control in horizontal layout.
         * @param options Caption and row settings.
         * @return The remaining space for the editor.
         */
        UI::Panel& buildRow(const Options& options)
        {
            createChild<UI::Label>({
                .widget = {.name = "Caption"},
                .layout = {
                    .size = {.width = UI::Dimension::fixed(92), .height = UI::Dimension::dynamic()}
                },
                .text = {.value = options.caption, .style = Styles::caption()}
            });
            return createChild<UI::Panel>({
                .widget = {.name = "Control"},
                .layout = {
                    .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()}
                },
                .background = SDL_Color{0, 0, 0, 0}
            });
        }

        UI::Panel& area; ///< Protected child allocated the remaining width.
    };
}
