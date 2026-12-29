/**
 * @file
 * @brief Caption and control layout for editor properties.
 * @ingroup sandbox
 */
#pragma once

#include "Styles.hpp"
#include "../framework/UI/Container.hpp"
#include "../framework/UI/Label.hpp"
#include "../framework/UI/Panel.hpp"

/**
 * @brief Align a fixed caption column with a flexible area for any editor control.
 * @ingroup sandbox
 * @code
 * auto& row = column.createChild<PropertyRow>({
 *     .widget = {.layout = {
 *         .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()}
 *     }},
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
        UI::WidgetOptions widget = {}; ///< Row geometry and widget policies.
        const char* caption; ///< UTF-8 property name copied during construction.
    };

    /**
     * @brief Place the caption and control side by side in the supplied row bounds.
     * @param selected Effective theme supplied by the parent.
     * @param options Caption and shared widget settings.
     */
    PropertyRow(UI::ThemeHandle selected, const Options& options)
        : Container(selected, {
              .widget = options.widget,
              .direction = UI::Direction::Horizontal,
              .spacing = 8,
              .childAlignment = UI::CrossAlignment::Middle
          }),
          caption(createChild<UI::Label>({
              .widget = {
                  .name = "Caption",
                  .layout = {
                      .size = {.width = UI::Dimension::fixed(92), .height = UI::Dimension::dynamic()}
                  },
                  .allowDirectDestruction = false
              },
              .text = {.value = options.caption, .style = AppStyles::caption()}
          })),
          area(createChild<UI::Panel>({
              .widget = {
                  .name = "Control",
                  .layout = {
                      .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()}
                  },
                  .allowDirectDestruction = false
              },
              .background = SDL_Color{0, 0, 0, 0}
          })) {}

    /// @return The row-owned panel into which the caller places its control.
    UI::Panel& content() { return area; }

    /// @return Whether the caption has a usable SDL text object.
    bool valid() const { return caption.valid(); }

private:
    UI::Label& caption; ///< Fixed-width child owned by this row.
    UI::Panel& area; ///< Protected child allocated the remaining width.
};
