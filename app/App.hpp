/**
 * @file
 * @brief Sandbox implementation of the application lifecycle.
 * @ingroup sandbox
 */
#pragma once

#include "../framework/Application.hpp"
#include "../framework/EngineTime.hpp"
#include "../framework/Graphics/Graphics.hpp"
#include "../framework/Scheduling/Scheduler.hpp"
#include "../framework/UI/Canvas.hpp"
#include "../framework/UI/Container.hpp"
#include "../framework/UI/Window.hpp"
#include <memory>
#include <string>

/** @defgroup sandbox Toaster Sandbox
 *  @brief Example application using the framework.
 */

/**
 * @brief Exercises nested UI layout, frame diagnostics and mouse dragging.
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
     * @brief Load the sandbox font and build the sample window hierarchy.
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
        canvas->origin = {0, 0};
        auto& sampleWindow = canvas->create<UI::Window>({
            .bounds = {24, 24, 260, 236},
            .title = title,
            .engine = Graphics::textEngine(),
            .font = font
        });
        if (!sampleWindow.valid())
        {
            SDL_Log("Window title creation failed: %s", SDL_GetError());
            return false;
        }

        sandboxWindow = &sampleWindow;
        auto& content = sampleWindow.content();
        // The content panel already accounts for the title bar. Padding belongs to the column.
        auto& column = content.createChild<UI::Container>({
            .bounds = {0, 0, content.bounds.w, content.bounds.h},
            .direction = UI::Direction::Vertical,
            .padding = 16,
            .spacing = 8
        });

        auto& sampleLabel = column.createChild<UI::Label>({
            .bounds = {0, 0, 228, 26},
            .engine = Graphics::textEngine(),
            .font = font,
            .text = "0123456789 : ."
        });
        if (!sampleLabel.valid())
        {
            SDL_Log("Label creation failed: %s", SDL_GetError());
            return false;
        }

        column.createChild<UI::Panel>({
            .bounds = {0, 0, 228, 28},
            .background = {106, 193, 255, 255}
        });

        auto& row = column.createChild<UI::Container>({
            .bounds = {0, 0, 228, 56},
            .direction = UI::Direction::Horizontal,
            .spacing = 12
        });

        // Three 68-unit panels and two 12-unit gaps fill the 228-unit row.
        for (int i = 0; i < 3; ++i)
        {
            row.createChild<UI::Panel>({
                .bounds = {0, 0, 68, 56},
                .background = {84, 209, 195, 255}
            });
        }

        // This strip keeps its layout slot but draws above both Medium windows.
        auto& strip = column.createChild<UI::Panel>({
            .bounds = {0, 0, 228, 28},
            .background = {255, 196, 78, 255}
        });
        strip.setStrata(UI::Strata::High);

        auto& layersWindow = canvas->create<UI::Window>({
            .bounds = {204, 92, 340, 150},
            .title = "Layer test",
            .engine = Graphics::textEngine(),
            .font = font
        });

        // Even though the shadow belongs to the second window, it draws behind both.
        auto& shadow = layersWindow.createChild<UI::Panel>({
            .bounds = {8, 8, layersWindow.bounds.w, layersWindow.bounds.h},
            .background = {0, 0, 0, 150}
        });
        shadow.setStrata(UI::Strata::Low);

        auto& instructions = layersWindow.content().createChild<UI::Label>({
            .bounds = {96, 16, 228, 76},
            .engine = Graphics::textEngine(),
            .font = font,
            .text = "1  Raise sandbox\n2  Raise layer test"
        });
        if (!layersWindow.valid() || !instructions.valid())
        {
            SDL_Log("Layer test text creation failed: %s", SDL_GetError());
            return false;
        }

        timingTask = Scheduling::registerTask(
            {.name = "Frame statistics", .phase = Scheduling::Phase::PostUpdate},
            this, &App::logTiming);

        // Both requests target the same first frame. Only one should run.
        timingTask.request();
        if (!timingTask.request())
            SDL_Log("Scheduler: duplicate timing request coalesced");

        {
            auto temporary = Scheduling::registerTask(
                {.name = "Temporary probe", .phase = Scheduling::Phase::PostUpdate},
                this, &App::unexpectedCallback);
            temporary.request();
        }
        SDL_Log("Scheduler: temporary registration released before PostUpdate");
        return true;
    }

    /**
     * @brief Switch window order with 1 and 2 or drag the orange square.
     * @param event Borrowed SDL event forwarded by the host.
     */
    void handleEvent(const SDL_Event& event) override
    {
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat)
        {
            if (event.key.key == SDLK_1)
                canvas->bringToFront(*sandboxWindow);
            else if (event.key.key == SDLK_2)
                canvas->sendToBack(*sandboxWindow);
        }
        else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT)
        {
            const SDL_FPoint mouse = {event.button.x, event.button.y};
            if (SDL_PointInRectFloat(&mouse, &rectangle))
            {
                dragging = true;
                // Preserve the point where the pointer grabbed the square.
                grabOffset = {mouse.x - rectangle.x, mouse.y - rectangle.y};
            }
        }
        else if (event.type == SDL_EVENT_MOUSE_MOTION && dragging)
        {
            rectangle.x = event.motion.x - grabOffset.x;
            rectangle.y = event.motion.y - grabOffset.y;
        }
        else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && event.button.button == SDL_BUTTON_LEFT)
        {
            dragging = false;
        }
    }

    /// Request a fresh timing report once per completed FPS sample.
    void update() override
    {
		//test to see canvas moving with time
		//canvas->origin.x += 50.0f * EngineTime::deltaTime();
        
		if (EngineTime::fpsUpdated())
            timingTask.request();
    }

    /// Draw the canvas first, then draw the square directly in renderer coordinates.
    void render() override
    {
        SDL_Renderer* renderer = Graphics::renderer();
        canvas->render(renderer);

        SDL_SetRenderDrawColor(renderer, 255, 150, 50, 255);
        SDL_RenderFillRect(renderer, &rectangle);
    }

    /// Destroy the canvas and its widget tree before releasing the font borrowed by labels.
    void shutdown() override
    {
        timingTask.reset();
        sandboxWindow = nullptr;
        canvas.reset();
        if (font)
            TTF_CloseFont(font);
        font = nullptr;
    }

private:
    void logTiming()
    {
        SDL_Log("PostUpdate | Delta: %.2f ms | FPS: %.2f | Runtime: %.2f s",
                EngineTime::deltaTime() * 1000.0, EngineTime::fps(), EngineTime::runtime());
    }

    void unexpectedCallback()
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cancelled task ran unexpectedly");
    }

    Scheduling::TaskRegistration timingTask;
    static constexpr const char* title = "Toaster Sandbox";
    TTF_Font* font = nullptr;
    std::unique_ptr<UI::Canvas> canvas;
    UI::Window* sandboxWindow = nullptr; // Borrowed from the canvas.
    SDL_FRect rectangle = {350, 250, 100, 100};
    bool dragging = false;
    SDL_FPoint grabOffset = {};
};
