/**
 * @file
 * @brief Sandbox implementation of the application lifecycle.
 * @ingroup sandbox
 */
#pragma once

#include "../framework/Application.hpp"
#include "../framework/EngineTime.hpp"
#include "../framework/Events/Signal.hpp"
#include "../framework/Graphics/Graphics.hpp"
#include "../framework/Graphics/Renderer2D.hpp"
#include "../framework/World/Sprite.hpp"
#include "../framework/UI/Canvas.hpp"
#include "../framework/UI/Window.hpp"
#include "Resources.hpp"
#include "SandboxWindow.hpp"
#include "Theme.hpp"
#include "Selection.hpp"
#include <cmath>
#include <memory>
#include <optional>
#include <string>

/** @defgroup sandbox Toaster Sandbox
 *  @brief Example application using the framework.
 */

/**
 * @brief Owns the sandbox resources and creates windows in response to UI requests.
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
     * @brief Create two selectable sprites and the Dark and Plum launcher windows.
     * @return True on success. On failure the host calls shutdown() to release partial state.
     */
    bool init() override
    {
        const auto dark = AppTheme::dark();
        plum = AppTheme::plum();
        canvas = std::make_unique<UI::Canvas>(dark);
        if (!canvas->valid() || !dark.window.titleTextStyle.font ||
            !plum.valid() || !plum.button.textStyle.font || !plum.window.titleTextStyle.font)
        {
            SDL_Log("Failed to load sandbox fonts: %s", SDL_GetError());
            return false;
        }

        // Place the sprites once. Resizing the host leaves their world coordinates intact.
        const auto extent = canvas->size();
        world.emplace();
        auto* spark = AppTextures::spark();
        auto& orange = world->create<Framework::Sprite>({
            .name = "Orange Spark",
            .transform = {.position = {extent.width * 0.35f, extent.height * 0.55f}, .scale = {4, 4}},
            .zIndex = 10,
            .appearance = {.texture = spark, .colour = {255, 149, 48, 255}}
        });
        auto& blue = world->create<Framework::Sprite>({
            .name = "Blue Spark",
            .transform = {.position = {extent.width * 0.65f, extent.height * 0.55f}, .scale = {3, 3}},
            .zIndex = 20,
            .appearance = {.texture = spark, .colour = {64, 207, 255, 215}}
        });
        orangeSpark = orange.handle<Framework::Sprite>();
        blueSpark = blue.handle<Framework::Sprite>();

        auto& sandbox = canvas->create<SandboxWindow>({
            .name = "ToasterSandbox",
            .size = {260, 110},
            .position = UI::align(UI::Point::TopLeft, UI::inside(UI::Point::TopLeft), {24, 24}),
            .allowDirectDestruction = false,
            .title = title,
            .allowsMoving = true
        });

        auto& alternate = canvas->create<SandboxWindow>({
            .name = "PlumSandbox",
            .size = {260, 138},
            .position = UI::align(UI::Point::TopRight, UI::inside(UI::Point::TopRight), {24, 24}),
            .theme = plum,
            .allowDirectDestruction = false,
            .title = "Plum Sandbox",
            .allowsMoving = true
        });
        if (!sandbox.ready() || !alternate.ready())
            return false;

        spawnConnection = sandbox.spawnWindowRequested.connect(this, &App::spawnDefault);
        plumConnection = alternate.spawnWindowRequested.connect(this, &App::spawnPlum);
        return true;
    }

    /**
     * @brief Route mouse input to the canvas first and use unclaimed left presses to select or clear.
     * @param event Borrowed SDL event forwarded by the host.
     */
    void handleEvent(const SDL_Event& event) override
    {
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
        {
            const SDL_FPoint point{event.button.x, event.button.y};
            auto* widget = canvas->pointerDown(point, event.button.button, event.button.clicks);
            if (!widget && event.button.button == SDL_BUTTON_LEFT)
                selection.select(renderer.hitTest(world->renderScene(), point));
        }
        else if (event.type == SDL_EVENT_MOUSE_MOTION)
            canvas->pointerMove({event.motion.x, event.motion.y});
        else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP)
            canvas->pointerUp({event.button.x, event.button.y}, event.button.button, event.button.clicks);
        else if (event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE)
            canvas->pointerLeave();
        else if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST || event.type == SDL_EVENT_WINDOW_HIDDEN)
            canvas->cancelPointer();
        else if (event.type == SDL_EVENT_WINDOW_MOUSE_ENTER ||
                 (event.type == SDL_EVENT_WINDOW_FOCUS_GAINED && SDL_GetMouseFocus() == Graphics::window()))
        {
            SDL_FPoint mouse;
            SDL_GetMouseState(&mouse.x, &mouse.y);
            canvas->pointerMove(mouse);
        }
    }

    /// Announce expired selections and rotate the sparks without changing position or depth.
    void update() override
    {
        selection.refresh();
        const double seconds = EngineTime::runtime();
        if (auto* orange = orangeSpark.get())
            orange->transform.rotation = std::fmod(seconds * 30.0, 360.0);
        if (auto* blue = blueSpark.get())
            blue->transform.rotation = std::fmod(seconds * -55.0, 360.0);
    }

    /// Draw selection above the scene and below every UI window.
    void render() override
    {
        if (!renderer.render(world->renderScene()))
            SDL_Log("Scene drawing failed: %s", SDL_GetError());

        // A selected object can be non-visual. The dark backing keeps cyan legible on bright images.
        if (const auto* visual = dynamic_cast<const Framework::Visual2D*>(selection.get()))
        {
            constexpr Graphics::Stroke backing{.colour = {8, 15, 24, 215}, .thickness = 4};
            constexpr Graphics::Stroke outline{.colour = {64, 220, 255, 255}, .thickness = 2};
            if (!renderer.drawBounds(*visual, backing) || !renderer.drawBounds(*visual, outline))
                SDL_Log("Bounds drawing failed: %s", SDL_GetError());
        }
        canvas->render(Graphics::renderer());
    }

    /// Disconnect the app and release widget and sprite references before unloading assets.
    void shutdown() override
    {
        selection.clear();
        spawnConnection.disconnect();
        plumConnection.disconnect();
        canvas.reset();
        orangeSpark = {};
        blueSpark = {};
        world.reset();
    }

    /// Release the saved Plum theme before unloading the core collection.
    void unloadResources() override
    {
        plum = {};
        AppResources::core.unload();
    }

private:
    /// Inherit the canvas theme for the left column.
    void spawnDefault() { spawnWindow(std::nullopt, "Dark", UI::Point::TopLeft, windowCount); }

    /// Spawned windows are canvas siblings, so select Plum again for this column.
    void spawnPlum() { spawnWindow(plum, "Plum", UI::Point::TopRight, plumCount); }

    /**
     * @brief Compare inherited panels with a local override on every second window.
     * @param selected Optional theme for this entire window. Omit to inherit from the canvas.
     * @param themeName Name shown inside the example panel.
     * @param corner Launcher corner from which successive windows cascade inward.
     * @param count Number of windows spawned by this launcher, incremented here.
     */
    void spawnWindow(const std::optional<UI::Theme>& selected, const char* themeName,
                     UI::Point corner, unsigned& count)
    {
        const float offset = 28.0f * (count % 5);
        const auto titleText = "Test Window " + std::to_string(++count);
        const bool useInset = count % 2 == 0;
        const auto caption = std::string(themeName) + (useInset ? " / inset panel" : " theme");
        auto& window = canvas->create<UI::Window>({
            .name = caption + " / " + titleText,
            .size = {260, 116},
            .position = UI::align(corner, UI::inside(corner), {24 + offset, 186 + offset}),
            .theme = selected,
            .title = titleText.c_str(),
            .allowsClosing = true,
            .allowsMoving = true
        });
        UI::Panel::Options sample{
            .name = "SamplePanel",
            .size = {224, 38},
            .position = UI::align(UI::Point::Middle)
        };
        if (useInset)
            sample.style = AppStyles::inset;

        auto& panel = window.content().createChild<UI::Panel>(sample);
        auto& label = panel.createChild<UI::Label>({
            .name = "ThemeName",
            .position = UI::align(UI::Point::Middle),
            .sizing = {.width = UI::SizeMode::Dynamic, .height = UI::SizeMode::Dynamic},
            .text = caption.c_str()
        });
        if (!window.valid() || !label.valid())
        {
            SDL_Log("Failed to create %s: %s", titleText.c_str(), SDL_GetError());
            window.destroy();
        }
    }

    static constexpr const char* title = "Toaster Sandbox"; ///< Shared host and sandbox title.
    std::optional<Framework::World2D> world; ///< Constructed at init and released before textures unload.
    Graphics::Renderer2D renderer; ///< Draws the world before the UI.
    Framework::ObjectHandle<Framework::Sprite> orangeSpark; ///< Clockwise world sprite.
    Framework::ObjectHandle<Framework::Sprite> blueSpark; ///< Translucent counterclockwise world sprite.
    Selection selection; ///< Current editor target, independent of the sprite animation handles.
    std::unique_ptr<UI::Canvas> canvas; ///< Owns the persistent UI and disposable test windows.
    UI::Theme plum; ///< Second theme borrowing the same core font resources as Dark.
    unsigned windowCount = 0; ///< Left launcher's running spawn number.
    unsigned plumCount = 0; ///< Right launcher's independent spawn number.
    Events::Connection spawnConnection; ///< Left launcher subscription.
    Events::Connection plumConnection; ///< Right launcher subscription.
};
