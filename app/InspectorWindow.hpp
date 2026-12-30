/**
 * @file
 * @brief Read-only inspection of the selected object's reflected properties.
 * @ingroup sandbox
 */
#pragma once

#include "PropertyPanel.hpp"
#include "Selection.hpp"
#include "../framework/UI/Window.hpp"

/**
 * @brief Inspect the selection after animation without retaining a borrowed object.
 * @ingroup sandbox
 */
class InspectorWindow : public UI::Window
{
public:
    /**
     * @brief Keep one read-only panel for the lifetime of the window.
     * @param selected Effective canvas theme.
     * @param options Initial placement, title and window behaviour.
     */
    InspectorWindow(UI::ThemeHandle selected, const Options& options)
        : Window(selected, options),
          properties(content().createChild<PropertyPanel>({
              .widget = {.name = "Inspector properties", .hitTestMode = UI::HitTestMode::Disabled},
              .layout = {
                  .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()}
              },
              .heading = "Object",
              .emptyText = "No object selected"
          })) {}

    /**
     * @brief Resolve the current handle and pass a const view to the panel for this frame only.
     * @param selection Shared selection after the application has updated its objects.
     * @return Whether the readouts or empty-selection message are current.
     */
    bool refresh(const Selection& selection)
    {
        const auto* selected = selection.get();
        return properties.refresh(selected ? Reflection::view(*selected) : Reflection::Value{});
    }

private:
    PropertyPanel& properties; ///< Protected child owned by the window content.
};
