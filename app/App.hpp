/**
 * @file
 * @brief Sandbox implementation of the application lifecycle.
 * @ingroup sandbox
 */
#pragma once

#include "../framework/Application.hpp"
#include "../framework/EngineTime.hpp"
#include "../framework/Graphics/Graphics.hpp"
#include "../framework/Graphics/Renderer2D.hpp"
#include "../framework/World/Sprite.hpp"
#include "../framework/UI/Canvas.hpp"
#include "CompositionViewport.hpp"
#include "ReflectionDemo.hpp"
#include "Resources.hpp"
#include "InspectorWindow.hpp"
#include "EditWindow.hpp"
#include "CreateWindow.hpp"
#include "Toolbar.hpp"
#include "Theme.hpp"
#include "Selection.hpp"
#include <cmath>
#include <memory>
#include <optional>

/** @defgroup sandbox Toaster Sandbox
 *  @brief Example application using the framework.
 */

/**
 * @brief Owns the composition, its selection and the canvas displaying both.
 * @ingroup sandbox
 */
class App : public Framework::Application
{
public:
    /**
     * @brief Choose the sandbox display settings before graphics startup.
     * @return Initial desktop size, host resizing options and rendering preferences.
     */
    Framework::AppConfig configure() const override
    {
        return {
            .title = title,
            .width = 1280,
            .height = 720,
            .resizable = true,
            .maximized = false,
            .fillDocument = true,
            .vsync = true,
            .clearColor = {20, 25, 35, 255}
        };
    }

    /// @return Whether the sandbox fonts and spark texture are ready.
    bool loadResources() override { return AppResources::core.load(); }

    /**
     * @brief Create the composition, viewport and protected windows before their toolbar.
     * @return True on success. On failure the host calls shutdown() to release partial state.
     */
    bool init() override
    {
        const auto dark = AppTheme::dark();
        canvas = std::make_unique<UI::Canvas>(dark);

        // Place the sprites once. Resizing the host leaves their world coordinates intact.
        const auto extent = canvas->size();
        world.emplace();
        auto* spark = AppTextures::spark();
        catalogue.emplace(Composition::createCatalogue());
        ReflectionDemo::runCatalogue(*catalogue, spark);
        auto& orange = world->create<Framework::Sprite>({
            .object = {.name = "Orange Spark"},
            .transform = {.position = {extent.width * 0.35f, extent.height * 0.55f}, .scale = {4, 4}},
            .visual = {.zIndex = 10},
            .appearance = {.texture = spark, .colour = {255, 149, 48, 255}}
        });
        auto& blue = world->create<Framework::Sprite>({
            .object = {.name = "Blue Spark"},
            .transform = {.position = {extent.width * 0.65f, extent.height * 0.55f}, .scale = {3, 3}},
            .visual = {.zIndex = 20},
            .appearance = {.texture = spark, .colour = {64, 207, 255, 215}}
        });
        orangeSpark = orange.handle<Framework::Sprite>();
        blueSpark = blue.handle<Framework::Sprite>();
        ReflectionDemo::run(orange, blue);

        auto& viewport = canvas->create<CompositionViewport>({
            .widget = {.name = "Composition"},
            .layout = {
                .size = {.width = UI::Dimension::stretch(), .height = UI::Dimension::stretch()}
            },
            .world = *world,
            .renderer = renderer,
            .selection = selection
        });
        viewport.setStrata(UI::Strata::Background);

        inspector = &canvas->create<InspectorWindow>({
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
        editor = &canvas->create<EditWindow>({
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
        editor->hide();
        creator = &canvas->create<CreateWindow>({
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
            .catalogue = *catalogue, .world = *world, .selection = selection
        });
        creator->hide();
        toolbar = &canvas->create<Toolbar>({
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
            .canvas = *canvas,
            .creator = *creator, .editor = *editor, .inspector = *inspector
        });
        return inspector->refresh(selection);
    }

    /**
     * @brief Give the canvas first opportunity to handle input.
     * @param event Borrowed application event, including its consumption state.
     */
    void handleInput(Input::Event& event) override
    {
        canvas->handleInput(event);
    }

    /// Resolve selection and animation before sampling the live property panels.
    void update() override
    {
        selection.refresh();
        const double seconds = EngineTime::runtime();
        if (auto* orange = orangeSpark.get())
            orange->transform.rotation = std::fmod(orange->transform.rotation +
                                                   orangeRotationSpeed * EngineTime::deltaTime(), 360.0);
        if (auto* blue = blueSpark.get())
            blue->transform.rotation = std::fmod(seconds * -55.0, 360.0);

        toolbar->refresh();
        if (!editor->refresh())
            SDL_Log("Editor update failed: %s", SDL_GetError());
        if (!inspector->refresh(selection))
            SDL_Log("Inspector update failed: %s", SDL_GetError());
    }

    /// Draw the viewport and windows in canvas order.
    void render() override
    {
        canvas->render(Graphics::renderer());
    }

    /// Release widget and sprite references before unloading assets.
    void shutdown() override
    {
        toolbar = nullptr;
        inspector = nullptr;
        creator = nullptr;
        editor = nullptr;
        canvas.reset();
        selection.clear();
        orangeSpark = {};
        blueSpark = {};
        world.reset();
        catalogue.reset();
    }

    /// Unload shared fonts and textures after shutdown.
    void unloadResources() override { AppResources::core.unload(); }

private:
    static constexpr const char* title = "Toaster Sandbox"; ///< Shared host and sandbox title.
    std::optional<Framework::World2D> world; ///< Constructed at init and released before textures unload.
    std::optional<Composition::Catalogue> catalogue; ///< Built after assets load and retained through canvas teardown.
    Graphics::Renderer2D renderer; ///< Borrowed by the composition viewport.
    static constexpr double orangeRotationSpeed = 30.0; ///< Orange spark rotation in degrees per second.
    Framework::ObjectHandle<Framework::Sprite> orangeSpark; ///< Clockwise world sprite.
    Framework::ObjectHandle<Framework::Sprite> blueSpark; ///< Translucent counterclockwise world sprite.
    Selection selection; ///< Current editor target, independent of the sprite animation handles.
    std::unique_ptr<UI::Canvas> canvas; ///< Owns the viewport and windows. Released before the world.
    CreateWindow* creator = nullptr; ///< Protected canvas child retaining the draft while hidden.
    EditWindow* editor = nullptr; ///< Protected canvas child, borrowed until shutdown.
    InspectorWindow* inspector = nullptr; ///< Protected canvas child, borrowed until shutdown.
    Toolbar* toolbar = nullptr; ///< Protected canvas overlay, borrowed until shutdown.
};
