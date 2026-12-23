#pragma once

#include "../framework/Application.hpp"
#include "../framework/EngineTime.hpp"
#include "../framework/Graphics/Graphics.hpp"
#include "../framework/UI/Container.hpp"
#include "../framework/UI/Window.hpp"
#include <memory>
#include <string>

class App : public Framework::Application
{
public:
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

        sampleWindow = std::make_unique<UI::Window>(UI::Window::Options{
            .bounds = {20, 20, 260, 236},
            .title = title,
            .engine = Graphics::textEngine(),
            .font = font
        });
        if (!sampleWindow->valid())
        {
            SDL_Log("Window title creation failed: %s", SDL_GetError());
            return false;
        }

        auto& content = sampleWindow->content();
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

        for (int i = 0; i < 3; ++i)
        {
            row.createChild<UI::Panel>({
                .bounds = {0, 0, 68, 56},
                .background = {84, 209, 195, 255}
            });
        }

        column.createChild<UI::Panel>({
            .bounds = {0, 0, 228, 28},
            .background = {106, 193, 255, 180}
        });

        return true;
    }

    void handleEvent(const SDL_Event& event) override
    {
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT)
        {
            const SDL_FPoint mouse = {event.button.x, event.button.y};
            if (SDL_PointInRectFloat(&mouse, &rectangle))
            {
                dragging = true;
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

    void update() override
    {
        if (EngineTime::fpsUpdated())
        {
            // %.2f displays a floating-point number with two decimal places.
            SDL_Log("Delta: %.2f ms | FPS: %.2f | Runtime: %.2f s",
                    EngineTime::deltaTime() * 1000.0, EngineTime::fps(), EngineTime::runtime());
        }
    }

    void render() override
    {
        SDL_Renderer* renderer = Graphics::renderer();
        sampleWindow->render(renderer);

        SDL_SetRenderDrawColor(renderer, 255, 150, 50, 255);
        SDL_RenderFillRect(renderer, &rectangle);
    }

    void shutdown() override
    {
        sampleWindow.reset();
        if (font)
            TTF_CloseFont(font);
        font = nullptr;
    }

private:
    static constexpr const char* title = "Toaster Sandbox";
    TTF_Font* font = nullptr;
    std::unique_ptr<UI::Window> sampleWindow;
    SDL_FRect rectangle = {350, 250, 100, 100};
    bool dragging = false;
    SDL_FPoint grabOffset = {};
};
