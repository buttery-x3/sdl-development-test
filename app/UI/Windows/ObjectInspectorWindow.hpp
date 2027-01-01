/**
 * @file
 * @brief Read-only inspection of the selected object's reflected properties.
 * @ingroup app_windows
 */
#pragma once

#include "../Properties/PropertyPanel.hpp"
#include "../../World/ObjectSelection.hpp"
#include "../../../framework/UI/Window.hpp"

/**
 * @defgroup app_windows Editor windows
 * @ingroup app_ui
 * @brief Create, inspect and edit objects through the shared property panel.
 */

// Read-only inspection of the selected object's reflected properties.
namespace Editor
{
    /**
     * @brief Inspect the current selection without retaining a borrowed object.
     * @ingroup app_windows
     */
    class ObjectInspectorWindow : public UI::Window
    {
    public:
        /**
         * @brief Keep one read-only panel for the lifetime of the window.
         * @param context Parent and effective theme supplied by the widget tree.
         * @param options Initial placement, title and window behaviour.
         */
        ObjectInspectorWindow(const UI::WidgetContext& context, const Options& options)
            : Window(context, options),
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
        bool refresh(const ObjectSelection& selection)
        {
            const auto* selected = selection.get();
            return properties.refresh(selected ? Reflection::view(*selected) : Reflection::Value{});
        }

    private:
        PropertyPanel& properties; ///< Protected child owned by the window content.
    };
}
