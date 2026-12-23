#pragma once

#include <SDL3/SDL_pixels.h>
#include <string>

namespace Framework
{
    struct AppConfig
    {
        std::string title = "Application";
        int width = 800;
        int height = 600;
        bool vsync = true;
        SDL_Color clearColor = {0, 0, 0, 255};
    };
}
