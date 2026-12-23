#define SDL_MAIN_USE_CALLBACKS 1

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "app/App.hpp"
#include "framework/EngineTime.hpp"
#include "framework/Graphics/Graphics.hpp"

static App app;
static Framework::AppConfig config;

SDL_AppResult SDL_AppInit(void** appstate, int, char**)
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        SDL_Log("SDL initialization failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    config = app.configure();
    if (!Graphics::init(config))
    {
        SDL_Log("Graphics initialization failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    // From here on, shutdown must release even partially created app resources.
    *appstate = &app;
    if (!app.init())
        return SDL_APP_FAILURE;

    EngineTime::init();
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void*, SDL_Event* event)
{
    if (event->type == SDL_EVENT_QUIT)
        return SDL_APP_SUCCESS;

    app.handleEvent(*event);
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void*)
{
    EngineTime::update();
    app.update();

    SDL_Renderer* renderer = Graphics::renderer();
    const SDL_Color color = config.clearColor;
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_RenderClear(renderer);
    app.render();
    SDL_RenderPresent(renderer);

    return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void* appstate, SDL_AppResult)
{
    if (appstate)
        app.shutdown();

    Graphics::shutdown();
}
