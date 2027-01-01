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
#include "../../framework/Files/SaveDialog.hpp"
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
            // Offset the host on both axes so its local drag bounds are visible on resize.
            auto& frame = canvas.create<UI::Panel>({
                .widget = {.name = "Workspace", .hitTestMode = UI::HitTestMode::ChildrenOnly},
                .layout = {
                    .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::stretch()},
                    .padding = UI::Padding::edges({.left = 68, .top = 12, .right = 12, .bottom = 12})
                },
                .background = SDL_Color{10, 14, 21, 255}
            });
            frame.setStrata(UI::Strata::Background);
            auto& surface = frame.createChild<UI::Panel>({
                .widget = {.name = "Surface", .hitTestMode = UI::HitTestMode::ChildrenOnly},
                .layout = {
                    .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::stretch()},
                    .padding = UI::Padding::none()
                },
                .background = SDL_Color{20, 25, 35, 255}
            });
            viewport = &surface.createChild<EditorViewport>({
                .widget = {.name = "Editor viewport"},
                .layout = {
                    .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::stretch()}
                },
                .world = world,
                .renderer = renderer,
                .selection = selection
            });
            inspector = &createInspector();
            editor = &createEditor();
            auto& creator = createCreator(world, catalogue);
            // The host inherits Background. Its windows share the canvas-wide Medium layer.
            inspector->setStrata(UI::Strata::Medium);
            editor->setStrata(UI::Strata::Medium);
            creator.setStrata(UI::Strata::Medium);
            editor->hide();
            creator.hide();
            toolbar = &createToolbar(creator);
            toolbar->saveRequested.subscribe(*this, [this, &world] { saveScene(world); });
            saveDialog.completed.subscribe(*this, &EditorWorkspace::logSave);
        }

        /// @return Arranged viewport extent for placing the initial world objects.
        UI::Size size()
        {
            canvas.layout();
            const auto area = viewport->localBounds();
            return {area.w, area.h};
        }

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
            return viewport->createWindow<ObjectInspectorWindow>({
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
            return viewport->createWindow<ObjectEditorWindow>({
                .widget = {.name = "Edit"},
                .layout = {
                    .size = {.width = UI::Dimension::fixed(354), .height = UI::Dimension::dynamic()},
                    .position = UI::Position::manual({.x = 24, .y = 24}),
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
         * @return Viewport-owned creation window.
         */
        ObjectCreationWindow& createCreator(Framework::World2D& world, const ObjectCatalogue& catalogue)
        {
            return viewport->createWindow<ObjectCreationWindow>({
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
         * @param creator Viewport-owned window that retains its draft while hidden.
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
        Files::SaveDialog saveDialog; ///< Retains the completion signal across toolbar clicks.
        Graphics::Renderer2D renderer; ///< Outlives the viewport that borrows it.
        UI::Canvas canvas; ///< Sole owner of the widget tree.
        EditorViewport* viewport = nullptr; ///< Offset host of the three tool windows.
        ObjectInspectorWindow* inspector = nullptr; ///< Read-only selection view.
        ObjectEditorWindow* editor = nullptr; ///< Selection controls retained while hidden.
        Toolbar* toolbar = nullptr; ///< Displays the current visibility of all three tools.
    };
}
