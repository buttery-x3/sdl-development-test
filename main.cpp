/**
 * @file
 * @brief SDL callbacks that drive the configured application and shared services.
 * @ingroup core
 */

/**
 * @mainpage Toaster Sandbox API
 *
 * Start with @ref Framework::Application to see which hooks an app can override.
 * Follow @ref SDL_AppIterate to trace one frame from timing through presentation.
 *
 * @section topics Browse by topic
 * - @ref core — configure the host and follow startup, events and shutdown.
 * - @ref timing — measure an interval or read frame statistics.
 * - @ref scheduling — request member callbacks at explicit frame boundaries.
 * - @ref events — connect listeners and send synchronous notifications.
 * - @ref input — translate host input and poll physical keys.
 * - @ref reflection — discover types and access registered properties.
 * - @ref world — create world objects and track their lifetimes.
 * - @ref graphics — access the shared renderer and text engine.
 * - @ref ui — build a widget tree and arrange its children.
 * - @ref sandbox — see how the example app uses these systems together.
 */

/// Ask SDL to drive the application through the four callbacks below.
#define SDL_MAIN_USE_CALLBACKS 1

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "app/App.hpp"
#include "framework/EngineTime.hpp"
#include "framework/Graphics/Graphics.hpp"
#include "framework/Input/Input.hpp"
#include "framework/Scheduling/Scheduler.hpp"

/// Stable application instance borrowed by SDL callbacks until shutdown.
static App app;
/// Startup settings retained for the host's per-frame clear colour.
static Framework::AppConfig config;

/** @addtogroup core
 *  @{
 */

/**
 * @brief Initialise SDL, apply app settings and start the first frame interval.
 * @param[out] appstate Borrowed app pointer set when application initialisation begins.
 * @retval SDL_APP_CONTINUE Startup succeeded.
 * @retval SDL_APP_FAILURE SDL, graphics or application initialisation failed.
 */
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

    if (!app.loadResources())
    {
        app.unloadResources();
        return SDL_APP_FAILURE;
    }

    // From here on, shutdown must release even partially created app state.
    *appstate = &app;
    if (!app.init())
        return SDL_APP_FAILURE;

    // Exclude font loading and UI construction from the first frame interval.
    EngineTime::init();
    return SDL_APP_CONTINUE;
}

/**
 * @brief Handle quit, then dispatch each remaining event as translated input or raw SDL.
 * @param event Borrowed SDL event valid for this callback.
 * @return SDL_APP_SUCCESS on quit or SDL_APP_CONTINUE to keep running.
 */
SDL_AppResult SDL_AppEvent(void*, SDL_Event* event)
{
    if (event->type == SDL_EVENT_QUIT)
        return SDL_APP_SUCCESS;

    if (auto input = Input::translate(*event, Graphics::window()))
        app.handleInput(*input);
    else
        app.handleEvent(*event);
    return SDL_APP_CONTINUE;
}

/**
 * @brief Sample time, update application state, clear, draw and present one frame.
 * @note PreRender prepares the canvas lists. EndFrame runs deferred destruction
 * after presentation, so borrowed widget references may expire before the next frame.
 * @return SDL_APP_CONTINUE to request another iteration.
 */
SDL_AppResult SDL_AppIterate(void*)
{
    EngineTime::update();
    Scheduling::executePhase(Scheduling::Phase::BeginFrame);
    Scheduling::executePhase(Scheduling::Phase::PreUpdate);
    app.update();
    Scheduling::executePhase(Scheduling::Phase::PostUpdate);

    Scheduling::executePhase(Scheduling::Phase::PreRender);
    SDL_Renderer* renderer = Graphics::renderer();
    const SDL_Color color = config.clearColor;
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_RenderClear(renderer);
    app.render();
    SDL_RenderPresent(renderer);
    Scheduling::executePhase(Scheduling::Phase::EndFrame);
    Input::endFrame();

    return SDL_APP_CONTINUE;
}

/**
 * @brief Release app resources before the shared rendering services they depend on.
 * @param appstate Pointer set by SDL_AppInit, or null if startup stopped before app.init().
 */
void SDL_AppQuit(void* appstate, SDL_AppResult)
{
    if (appstate)
    {
        app.shutdown();
        app.unloadResources();
    }

    Graphics::shutdown();
}

/** @} */
