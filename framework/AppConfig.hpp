/**
 * @file
 * @brief Startup settings shared by the application and graphics system.
 * @ingroup core
 */
#pragma once

#include <SDL3/SDL_pixels.h>
#include <string>

/**
 * @brief Application lifecycle and startup configuration.
 * @ingroup core
 */
namespace Framework
{
    /**
     * @brief Settings read once before graphics initialisation.
     * @ingroup core
     */
    struct AppConfig
    {
        /// UTF-8 title for the SDL window.
        std::string title = "Application";
        /// Initial window width in SDL window coordinates.
        int width = 800;
        /// Initial window height in SDL window coordinates.
        int height = 600;
        /// Allow the user to resize the host window.
        bool resizable = false;
        /// Start the desktop window maximized while keeping its initial restore size.
        bool maximized = false;
        /// On web, let SDL fill the browser viewport and follow its size without entering fullscreen.
        bool fillDocument = false;
        /// Request synchronised presentation when the renderer supports it.
        bool vsync = true;
        /// RGBA colour used to clear each frame before application rendering.
        SDL_Color clearColor = {0, 0, 0, 255};
    };
}
