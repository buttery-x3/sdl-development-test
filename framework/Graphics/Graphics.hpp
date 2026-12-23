#pragma once

#include "../AppConfig.hpp"
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

namespace Graphics
{
    namespace Internal
    {
        inline SDL_Window* window = nullptr;
        inline SDL_Renderer* renderer = nullptr;
        inline TTF_TextEngine* textEngine = nullptr;
    }

    inline SDL_Window* window() { return Internal::window; }
    inline SDL_Renderer* renderer() { return Internal::renderer; }
    inline TTF_TextEngine* textEngine() { return Internal::textEngine; }

    inline bool init(const Framework::AppConfig& config)
    {
        if (!SDL_CreateWindowAndRenderer(config.title.c_str(), config.width, config.height,
                                         0, &Internal::window, &Internal::renderer))
            return false;

        if (!SDL_SetRenderVSync(renderer(), config.vsync ? 1 : 0))
            SDL_Log("Could not set VSync: %s", SDL_GetError());

        if (!TTF_Init())
            return false;

        Internal::textEngine = TTF_CreateRendererTextEngine(renderer());
        return textEngine() != nullptr;
    }

    inline void shutdown()
    {
        if (textEngine())
            TTF_DestroyRendererTextEngine(textEngine());
        if (TTF_WasInit())
            TTF_Quit();
        if (renderer())
            SDL_DestroyRenderer(renderer());
        if (window())
            SDL_DestroyWindow(window());

        Internal::textEngine = nullptr;
        Internal::renderer = nullptr;
        Internal::window = nullptr;
    }
}
