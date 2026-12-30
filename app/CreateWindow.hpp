/**
 * @file
 * @brief Configure and create composition objects from application defaults.
 * @ingroup sandbox
 */
#pragma once

#include "CompositionCatalogue.hpp"
#include "PropertyPanel.hpp"
#include "Selection.hpp"
#include "../framework/UI/Window.hpp"

/**
 * @brief Keep a reusable draft across creation, folding and hiding.
 * @ingroup sandbox
 * Changing type or pressing Reset replaces the draft and retires its controls.
 * Only Create adds a world object. Selection then updates Inspector and Edit.
 */
class CreateWindow : public UI::Window
{
public:
    /// Window appearance and the application services borrowed until teardown.
    struct Options
    {
        UI::WidgetOptions widget = {}; ///< Shared policies for the protected window.
        UI::LayoutOptions layout = {}; ///< Initial placement and dimensions.
        UI::TextOptions title = {}; ///< Title bar caption.
        std::optional<UI::WindowStyle> style = {}; ///< Optional local appearance.
        UI::WindowBehaviour behaviour = {}; ///< Closing should hide this toolbar-owned tool.
        const Composition::Catalogue& catalogue; ///< Stable entries, populated before window creation.
        Framework::World2D& world; ///< Destination for new objects.
        Selection& selection; ///< Receives the newly created object's handle.
    };

    /**
     * @brief Build the chooser in catalogue order and select the first available type.
     * @param selected Theme supplied by the canvas.
     * @param options Catalogue, world and selection must outlive this window.
     */
    CreateWindow(UI::ThemeHandle selected, const Options& options)
        : Window(selected, {.widget = options.widget, .layout = options.layout, .title = options.title,
                            .style = options.style, .behaviour = options.behaviour}),
          world(options.world), selection(options.selection),
          column(content().createChild<UI::Container>({
              .layout = {.size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()}},
              .spacing = 10
          })),
          choices(buttonRow("Types")),
          properties(column.createChild<PropertyPanel>({
              .widget = {.name = "Draft properties"},
              .layout = {.size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::dynamic()}},
              .mode = PropertyPanel::Mode::Editable,
              .showType = false,
              .emptyText = "No types available"
          }))
    {
        for (const auto& type : options.catalogue.types())
        {
            auto& button = choices.createChild<UI::Button>({
                .widget = {.name = std::string(type.name())},
                .layout = {.size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::stretch()}},
                .text = {.value = type.name()}, .style = AppStyles::tool()
            });
            button.clicked.subscribe(*this, [this, &type](UI::Button& clicked) { choose(type, clicked); });
            if (!selectedType)
                choose(type, button);
        }

        if (!selectedType)
        {
            choices.collapse();
            properties.edit({});
            return;
        }

        auto& actions = buttonRow("Actions");
        const UI::LayoutOptions fill{
            .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::stretch()}
        };
        auto& reset = actions.createChild<UI::Button>({
            .widget = {.name = "Reset"}, .layout = fill, .text = {.value = "Reset"}, .style = AppStyles::tool()
        });
        auto& create = actions.createChild<UI::Button>({
            .widget = {.name = "Create"}, .layout = fill, .text = {.value = "Create"}
        });
        reset.clicked.subscribe(*this, [this](auto&) { resetDraft(); });
        create.clicked.subscribe(*this, [this](auto&) { createObject(); });
    }

private:
    /**
     * @param name Diagnostic name for the row.
     * @return Column-owned stack whose buttons share the available width.
     */
    UI::Container& buttonRow(const char* name)
    {
        return column.createChild<UI::Container>({
            .widget = {.name = name},
            .layout = {.size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::fixed(32)}},
            .direction = UI::Direction::Horizontal, .spacing = 6
        });
    }

    /**
     * @brief Preserve edits on a repeated click. Reset is the explicit way to discard them.
     * @param type Stable catalogue entry.
     * @param button Corresponding choice in the type row.
     */
    void choose(const Composition::ObjectType& type, UI::Button& button)
    {
        if (selectedType == &type)
            return;
        if (activeButton)
            activeButton->setSelected(false);
        selectedType = &type;
        activeButton = &button;
        activeButton->setSelected(true);
        resetDraft();
    }

    /// Replace the owner before retiring old editors so stale targets cannot access the new draft.
    void resetDraft()
    {
        draft = std::make_shared<Composition::Draft>(selectedType->createDraft());
        if (!properties.edit(PropertyTarget::draft(draft)))
            throw std::runtime_error("Could not display the creation draft");
    }

    /// Submit the latest committed values and keep this configuration for repeated placement.
    void createObject()
    {
        auto& object = draft->create(world);
        selection.select(object.handle());
    }

    Framework::World2D& world; ///< Application-owned destination.
    Selection& selection; ///< Shared with the viewport, Inspector and Edit.
    UI::Container& column; ///< Content-owned vertical stack.
    UI::Container& choices; ///< Persistent type buttons.
    PropertyPanel& properties; ///< Generated controls holding weak access to the draft.
    const Composition::ObjectType* selectedType = nullptr; ///< Borrowed from the application catalogue.
    UI::Button* activeButton = nullptr; ///< Selected button, owned by choices.
    std::shared_ptr<Composition::Draft> draft; ///< Only persistent owner, released before assets unload.
};
