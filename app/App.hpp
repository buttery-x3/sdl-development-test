/**
 * @file
 * @brief Sandbox implementation of the application lifecycle.
 * @ingroup sandbox
 */
#pragma once

#include "../framework/Application.hpp"
#include "../framework/Events/Signal.hpp"
#include "../framework/Graphics/Graphics.hpp"
#include "../framework/UI/Canvas.hpp"
#include "../framework/UI/Window.hpp"
#include "SandboxWindow.hpp"
#include <memory>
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
     * @return Window title, initial size, VSync preference and clear colour.
     */
    Framework::AppConfig configure() const override
    {
        return {
            .title = title,
            .width = 800,
            .height = 600,
            .vsync = true,
            .clearColor = {20, 25, 35, 255}
        };
    }

    /**
     * @brief Load the sandbox font and connect the persistent window to the app.
     * @return True on success. On failure the host calls shutdown() to release partial state.
     */
    bool init() override
    {
        std::string fontPath = "assets/fonts/IBMPlexMono-Regular.ttf";

        // Resolve assets relative to the executable, even when launched from another folder.
        if (const char* basePath = SDL_GetBasePath())
            fontPath.insert(0, basePath);

        font = TTF_OpenFont(fontPath.c_str(), 20);
        if (!font)
        {
            SDL_Log("Failed to open %s: %s", fontPath.c_str(), SDL_GetError());
            return false;
        }

        canvas = std::make_unique<UI::Canvas>();
        auto& sandbox = canvas->create<SandboxWindow>({
            .name = "ToasterSandbox",
            .bounds = {24, 24, 260, 110},
            .allowDirectDestruction = false,
            .title = title,
            .engine = Graphics::textEngine(),
            .font = font,
            .allowsMoving = true
        });
        if (!sandbox.ready())
            return false;

        spawnConnection = sandbox.spawnWindowRequested.connect(this, &App::spawnWindow);
        return true;
    }

    /**
     * @brief Forward mouse input and focus changes to the canvas.
     * @param event Borrowed SDL event forwarded by the host.
     */
    void handleEvent(const SDL_Event& event) override
    {
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
            canvas->pointerDown({event.button.x, event.button.y}, event.button.button, event.button.clicks);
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

    /// Draw all sandbox windows in canvas order.
    void render() override
    {
        canvas->render(Graphics::renderer());
    }

    /// Disconnect the app and release every label before closing the shared font.
    void shutdown() override
    {
        spawnConnection.disconnect();
        canvas.reset();
        if (font)
            TTF_CloseFont(font);
        font = nullptr;
    }

private:
    /**
     * @brief Create a numbered window in the sandbox cascade on button activation.
     * The canvas owns the new window. Failed setup schedules removal at EndFrame.
     */
    void spawnWindow()
    {
        // Repeat the cascade so each new close button stays inside the sandbox.
        const float offset = 28.0f * (windowCount % 5);
        const auto titleText = "Test Window " + std::to_string(++windowCount);
        auto& window = canvas->create<UI::Window>({
            .name = titleText,
            .bounds = {308 + offset, 24 + offset, 240, 110},
            .title = titleText.c_str(),
            .engine = Graphics::textEngine(),
            .font = font,
            .allowsClosing = true,
            .allowsMoving = true
        });
        if (!window.valid())
        {
            SDL_Log("Failed to create %s: %s", titleText.c_str(), SDL_GetError());
            window.destroy();
        }
    }

    static constexpr const char* title = "Toaster Sandbox"; ///< Shared host and sandbox title.
    TTF_Font* font = nullptr; ///< App-owned font closed after the canvas releases all labels.
    std::unique_ptr<UI::Canvas> canvas; ///< Owns the persistent UI and disposable test windows.
    unsigned windowCount = 0; ///< Running spawn number, including windows already closed.
    Events::Connection spawnConnection; ///< Keeps the sandbox's spawn request connected until shutdown.
};
