/**
 * @file
 * @brief Edit the current object selection through reflected controls.
 * @ingroup app_windows
 */
#pragma once

#include "../Properties/PropertyPanel.hpp"
#include "../../World/ObjectSelection.hpp"
#include "../../../framework/UI/Window.hpp"

// Edit the current object selection through reflected controls.
namespace Editor
{
    /**
     * @brief Replace the editing session synchronously on each selection change.
     * @ingroup app_windows
     * Ordinary pointer focus loss submits before viewport selection. Replacing a target
     * programmatically retires unfinished controls without submitting their drafts.
     */
    class ObjectEditorWindow : public UI::Window
    {
    public:
        /// Window configuration and the application-owned selection.
        struct Options
        {
            UI::WidgetOptions widget = {}; ///< Shared window policies.
            UI::LayoutOptions layout = {}; ///< Initial placement and dimensions.
            UI::TextOptions title = {}; ///< Title bar caption.
            std::optional<UI::WindowStyle> style = {}; ///< Optional local appearance.
            UI::WindowBehaviour behaviour = {}; ///< Movement, folding and close policy.
            ObjectSelection& selection; ///< Must outlive the window.
        };

        /**
         * @param selected Canvas theme.
         * @param options Window settings and the selection observed until shutdown.
         */
        ObjectEditorWindow(UI::ThemeHandle selected, const Options& options)
            : Window(selected, {.widget = options.widget, .layout = options.layout, .title = options.title,
                                .style = options.style, .behaviour = options.behaviour}),
              selection(options.selection),
              properties(content().createChild<PropertyPanel>({
                  .widget = {.name = "Edit properties"},
                  .layout = {.size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()}},
                  .mode = PropertyPanel::Mode::Editable,
                  .heading = "Object",
                  .emptyText = "Select an object to edit"
              }))
        {
            selection.changed.subscribe(*this, &ObjectEditorWindow::onSelectionChanged);
            onSelectionChanged();
        }

        /// @return Whether idle fields follow the latest object values after animation.
        bool refresh() { return properties.refresh(); }

    private:
        /// Retire old inputs immediately, including when switching between two sprites.
        void onSelectionChanged()
        {
            if (!properties.edit(PropertyTarget::object(selection.get())))
                SDL_Log("Could not update edit target: %s", SDL_GetError());
        }

        ObjectSelection& selection; ///< Borrowed from App, shared with the viewport.
        PropertyPanel& properties; ///< Protected child owning the current controls.
    };
}
