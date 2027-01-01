/**
 * @file
 * @brief Assemble the editor canvas and coordinate its permanent tools.
 * @ingroup app_ui
 */
#pragma once

#include "EditorViewport.hpp"
#include "Styling/Theme.hpp"
#include "Toolbar.hpp"
#include "Windows/ObjectCreationWindow.hpp"
#include "Windows/ObjectEditorWindow.hpp"
#include "Windows/ObjectInspectorWindow.hpp"
#include "../World/ObjectCatalogue.hpp"
#include "../World/ObjectSelection.hpp"
#include "../../framework/Files/OpenDialog.hpp"
#include "../../framework/Files/SaveDialog.hpp"
#include "../../framework/Reflection/ActionMap.hpp"
#include "../../framework/World/SceneSerialization.hpp"
#include "../../framework/Graphics/Renderer2D.hpp"
#include "../../framework/UI/Canvas.hpp"

// The workspace owns the interface. The application owns the world it displays.
namespace Editor
{
    /**
     * @brief Keep the viewport, tool windows and toolbar together for one canvas lifetime.
     * @ingroup app_ui
     * The windows hide on close so the toolbar can safely reopen the same instances.
     */
    class EditorWorkspace : public Events::Subscriber
    {
    public:
        /**
         * @brief Build the protected tools before connecting the toolbar to them.
         * @param world Editable objects shared by the viewport and Create window.
         * @param catalogue Available creation types, stable until teardown.
         * @param selection Shared editor selection. All three arguments must outlive the workspace.
         */
        EditorWorkspace(Framework::World2D& world, const ObjectCatalogue& catalogue, ObjectSelection& selection)
            : selection(selection), canvas(Theme::dark())
        {
            auto& viewport = canvas.create<EditorViewport>({
                .widget = {.name = "Editor viewport"},
                .layout = {
                    .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::stretch()}
                },
                .world = world,
                .renderer = renderer,
                .selection = selection
            });
            viewport.setStrata(UI::Strata::Background);

            inspector = &createInspector();
            editor = &createEditor();
            auto& creator = createCreator(world, catalogue);
            editor->hide();
            creator.hide();
            toolbar = &createToolbar(creator);
            bindFileActions(world);
            openDialog.completed.subscribe(*this, [this, &world, &catalogue](const Files::OpenResult& result) {
                loadScene(result, world, catalogue);
            });
            saveDialog.completed.subscribe(*this, &EditorWorkspace::logSave);
        }

        /// @return Current canvas extent. The background viewport fills the canvas.
        UI::Size size() const { return canvas.size(); }

        /// @param event Borrowed input with consumption shared across the application.
        void handleInput(Input::Event& event) { canvas.handleInput(event); }

        /// @return Whether both property windows reflect the current selection.
        bool refresh()
        {
            toolbar->refresh();
            const bool edited = editor->refresh();
            const bool inspected = inspector->refresh(selection);
            return edited && inspected;
        }

        /// Draw the viewport and tools in canvas order.
        void render() { canvas.render(Graphics::renderer()); }

    private:
        /**
         * @brief Bind file requests once. The toolbar listeners keep the callbacks after setup.
         * @param world Application-owned world borrowed by Save for the workspace lifetime.
         * @throws std::logic_error If a required toolbar request cannot be bound.
         */
        void bindFileActions(Framework::World2D& world)
        {
            Reflection::ActionMap actions;
            actions.add("openScene", *this, &EditorWorkspace::openScene);
            actions.add("saveScene", *this, [this, &world] { saveScene(world); });

            auto source = Reflection::view(*toolbar);
            if (!Reflection::subscribe(source, "openRequested", actions, "openScene"))
                throw std::logic_error("Cannot bind toolbar openRequested to openScene");
            if (!Reflection::subscribe(source, "saveRequested", actions, "saveScene"))
                throw std::logic_error("Cannot bind toolbar saveRequested to saveScene");
        }

        /// Launch the single-file picker within the toolbar click to preserve browser user activation.
        void openScene()
        {
            if (!openDialog.open({
                .title = "Open scene",
                .filters = {{.name = "Scene files", .extensions = {"json"}}}
            }))
                SDL_Log("Open already pending");
        }

        /**
         * @brief Apply one document on the main thread before the next editor update.
         * @param result Borrowed for the duration of the dialog completion.
         * @param world Existing destination shared with Create, Save and the viewport.
         * @param catalogue Supported scene object types.
         * @note Cancellation, validation and creation failures leave the selection intact.
         */
        void loadScene(const Files::OpenResult& result, Framework::World2D& world, const ObjectCatalogue& catalogue)
        {
            if (result.cancelled())
                return;
            if (result.failed())
            {
                SDL_Log("Open failed: %s", result.error().c_str());
                return;
            }

            const auto& document = result.documents().front();
            try
            {
                const auto scene = Framework::SceneSerialization::read(document.text(), catalogue);
                scene.replaceContents(world);
            }
            catch (const std::exception& error)
            {
                SDL_Log("Could not open %s: %s", document.name.c_str(), error.what());
                return;
            }

            // A browser picker can return while an interaction is in progress.
            canvas.cancelPointer();
            selection.clear();
            SDL_Log("Opened scene: %s", document.name.c_str());
        }

        /**
         * @brief Capture once during the click so subsequent edits cannot change the saved bytes.
         * @param world Live objects displayed by the viewport.
         */
        void saveScene(const Framework::World2D& world)
        {
            if (saveDialog.pending())
                return;
            try
            {
                const auto scene = Framework::Scene2D::capture(world);
                auto document = Files::Document::fromText("Untitled.scene.json",
                    Framework::SceneSerialization::write(scene, {.pretty = true}));
                saveDialog.save(std::move(document), {
                    .title = "Save scene",
                    .filters = {{.name = "Scene files", .extensions = {"json"}}}
                });
            }
            catch (const std::exception& error)
            {
                SDL_Log("Could not prepare scene for saving: %s", error.what());
            }
        }

        /// @param result Temporary diagnostic distinguishing a confirmed write from a download request.
        void logSave(const Files::SaveResult& result)
        {
            if (result.saved())
                SDL_Log("Scene saved");
            else if (result.downloadRequested())
                SDL_Log("Scene download requested");
            else if (result.cancelled())
                SDL_Log("Save cancelled");
            else
                SDL_Log("Save failed: %s", result.error().c_str());
        }

        /// @return Initially visible read-only window anchored at the upper right.
        ObjectInspectorWindow& createInspector()
        {
            return canvas.create<ObjectInspectorWindow>({
                .widget = {.name = "Inspector"},
                .layout = {
                    .size = {.width = UI::Dimension::fixed(264), .height = UI::Dimension::dynamic()},
                    .position = UI::Position::aligned({
                        .anchor = UI::Point::TopRight,
                        .alignment = UI::Point::TopRight,
                        .offset = {.direction = UI::OffsetDirection::Inside, .x = 24, .y = 24}
                    }),
                    .padding = UI::Padding::uniform(14)
                },
                .title = {.value = "Inspector"},
                .behaviour = {
                    .defaultCloseButton = true,
                    .closeBehaviour = UI::CloseBehaviour::Hide,
                    .allowsMoving = true,
                    .defaultCollapseButton = true
                }
            });
        }

        /// @return Selection editor positioned beside the toolbar.
        ObjectEditorWindow& createEditor()
        {
            return canvas.create<ObjectEditorWindow>({
                .widget = {.name = "Edit"},
                .layout = {
                    .size = {.width = UI::Dimension::fixed(354), .height = UI::Dimension::dynamic()},
                    .position = UI::Position::manual({.x = 84, .y = 24}),
                    .padding = UI::Padding::uniform(14)
                },
                .title = {.value = "Edit"},
                .behaviour = {
                    .defaultCloseButton = true, .closeBehaviour = UI::CloseBehaviour::Hide,
                    .allowsMoving = true, .defaultCollapseButton = true
                },
                .selection = selection
            });
        }

        /**
         * @param world Destination for submitted drafts.
         * @param catalogue Stable list of creation choices.
         * @return Canvas-owned creation window.
         */
        ObjectCreationWindow& createCreator(Framework::World2D& world, const ObjectCatalogue& catalogue)
        {
            return canvas.create<ObjectCreationWindow>({
                .widget = {.name = "Create"},
                .layout = {
                    .size = {.width = UI::Dimension::fixed(354), .height = UI::Dimension::dynamic()},
                    .position = UI::Position::aligned({.anchor = UI::Point::Top, .alignment = UI::Point::Top,
                        .offset = {.y = 24}}),
                    .padding = UI::Padding::uniform(14)
                },
                .title = {.value = "Create"},
                .behaviour = {
                    .defaultCloseButton = true, .closeBehaviour = UI::CloseBehaviour::Hide,
                    .allowsMoving = true, .defaultCollapseButton = true
                },
                .catalogue = catalogue, .world = world, .selection = selection
            });
        }

        /**
         * @param creator Canvas-owned window that retains its draft while hidden.
         * @return Toolbar bound to all three protected windows.
         */
        Toolbar& createToolbar(ObjectCreationWindow& creator)
        {
            return canvas.create<Toolbar>({
                .widget = {.name = "Toolbar"},
                .layout = {
                    .size = {.width = UI::Dimension::dynamic(), .height = UI::Dimension::dynamic()},
                    .position = UI::Position::aligned({
                        .anchor = UI::Point::TopLeft,
                        .alignment = UI::Point::TopLeft,
                        .offset = {.direction = UI::OffsetDirection::Inside, .x = 8, .y = 8}
                    }),
                    .padding = UI::Padding::none()
                },
                .canvas = canvas,
                .creator = creator, .editor = *editor, .inspector = *inspector
            });
        }

        ObjectSelection& selection; ///< Borrowed from the application.
        Files::OpenDialog openDialog; ///< Delivers one picked scene while the workspace lives.
        Files::SaveDialog saveDialog; ///< Retains the completion signal across toolbar clicks.
        Graphics::Renderer2D renderer; ///< Outlives the viewport that borrows it.
        UI::Canvas canvas; ///< Sole owner of the widget tree.
        ObjectInspectorWindow* inspector = nullptr; ///< Read-only selection view.
        ObjectEditorWindow* editor = nullptr; ///< Selection controls retained while hidden.
        Toolbar* toolbar = nullptr; ///< Displays the current visibility of all three tools.
    };
}
