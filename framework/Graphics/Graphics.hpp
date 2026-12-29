/**
 * @file
 * @brief SDL window, renderer and text engine lifetime.
 * @ingroup graphics
 */
#pragma once

#include "../AppConfig.hpp"
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

/** @defgroup graphics Graphics
 *  @brief Shared rendering resources for the application and UI.
 */

/**
 * @brief Owns the SDL window, renderer and SDL_ttf text engine.
 * @ingroup graphics
 * @note Accessors borrow resources between successful init() and shutdown().
 */
namespace Graphics
{
    /** @brief Resource handles retained for cleanup, including partial initialisation.
     *  @ingroup graphics
     */
    namespace Internal
    {
        inline SDL_Window* window = nullptr;         ///< Host window owned by Graphics.
        inline SDL_Renderer* renderer = nullptr;     ///< Renderer tied to the host window.
        inline TTF_TextEngine* textEngine = nullptr; ///< Release before its renderer.
    }

    /** @addtogroup graphics
     *  @{
     */

    /**
     * @brief Access the host window.
     * @return Borrowed SDL window or nullptr when unavailable.
     */
    inline SDL_Window* window() { return Internal::window; }

    /**
     * @brief Access the renderer used to draw the current frame.
     * @return Borrowed renderer or nullptr when unavailable.
     */
    inline SDL_Renderer* renderer() { return Internal::renderer; }

    /**
     * @brief Access the text engine attached to the shared renderer.
     * @return Borrowed text engine or nullptr when unavailable.
     */
    inline TTF_TextEngine* textEngine() { return Internal::textEngine; }

    /**
     * @brief Create the host window, renderer and text engine.
     * @param config Window settings and requested VSync mode.
     * @pre SDL video is initialised.
     * @return False on resource creation failure. Unsupported VSync only logs a warning.
     * @see shutdown()
     */
    inline bool init(const Framework::AppConfig& config)
    {
        SDL_WindowFlags flags = config.resizable ? SDL_WINDOW_RESIZABLE : 0;
#ifdef __EMSCRIPTEN__
        // SDL owns both the canvas drawing buffer and its size on the page.
        if (config.fillDocument)
            flags |= SDL_WINDOW_FILL_DOCUMENT;
#else
        if (config.maximized)
            flags |= SDL_WINDOW_MAXIMIZED;
#endif

        if (!SDL_CreateWindowAndRenderer(config.title.c_str(), config.width, config.height,
                                         flags, &Internal::window, &Internal::renderer))
            return false;

        if (!SDL_SetRenderVSync(renderer(), config.vsync ? 1 : 0))
            SDL_Log("Could not set VSync: %s", SDL_GetError());

        if (!TTF_Init())
            return false;

        Internal::textEngine = TTF_CreateRendererTextEngine(renderer());
        return textEngine() != nullptr;
    }

    /**
     * @brief Release graphics resources in reverse order, including after failed startup.
     * @pre The application has released its text objects and fonts.
     */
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

    /** @} */
}
