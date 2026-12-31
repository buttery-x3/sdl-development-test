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
 * - @ref async — deliver external results on the application thread.
 * - @ref events — connect listeners and send synchronous notifications.
 * - @ref input — translate host input and poll physical keys.
 * - @ref file_access — work with file contents, filters and dialog outcomes.
 * - @ref json — read and construct JSON documents in memory.
 * - @ref serialization — convert reflected configurations to and from JSON.
 * - @ref reflection — discover types and access registered properties.
 * - @ref world — create world objects and track their lifetimes.
 * - @ref resources - share loaded assets and preload dependencies.
 * - @ref graphics — access the shared renderer and text engine.
 * - @ref ui — build a widget tree and arrange its children.
 * - @ref sandbox — see how the example app uses these systems together.
 */

/// Ask SDL to drive the application through the four callbacks below.
#define SDL_MAIN_USE_CALLBACKS 1

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <exception>
#include <type_traits>

#include "app/App.hpp"
#include "framework/Async/CompletionQueue.hpp"
#include "framework/EngineTime.hpp"
#include "framework/Graphics/Graphics.hpp"
#include "framework/Input/Input.hpp"
#include "framework/Scheduling/Scheduler.hpp"
#include "framework/Resources/ResourceManager.hpp"

/// Stable application instance borrowed by SDL callbacks until shutdown.
static Editor::App app;
/// Startup settings retained for the host's per-frame clear colour.
static Framework::AppConfig config;
/// Unload even a partially loaded resource collection if loadResources() fails or throws.
static bool resourcesStarted = false;

/** @addtogroup core
 *  @{
 */

/**
 * @brief Keep C++ failures inside the SDL callback that received control.
 * @tparam Action Synchronous operation returning SDL_AppResult or void for cleanup.
 * @param context Callback or shutdown phase to identify in the log.
 * @param action Work to attempt once. No exception may cross back into SDL.
 * @return The operation's result, success for completed cleanup, or failure after logging.
 */
template<class Action>
static SDL_AppResult guardCallback(const char* context, Action action) noexcept
{
    try
    {
        if constexpr (std::is_void_v<decltype(action())>)
        {
            action();
            return SDL_APP_SUCCESS;
        }
        else
            return action();
    }
    catch (const std::exception& error)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s: %s", context, error.what());
    }
    catch (...)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s: unknown C++ exception", context);
    }
    return SDL_APP_FAILURE;
}

/**
 * @brief Initialise SDL, apply app settings and start the first frame interval.
 * @param[out] appstate Null until init() starts, then a borrowed app pointer even on failure.
 * @retval SDL_APP_CONTINUE Startup succeeded.
 * @retval SDL_APP_FAILURE SDL, graphics or application initialisation failed.
 */
SDL_AppResult SDL_AppInit(void** appstate, int, char**)
{
    *appstate = nullptr;
    return guardCallback("SDL_AppInit", [appstate] {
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

        resourcesStarted = true;
        if (!app.loadResources())
            return SDL_APP_FAILURE;

        // From here on, shutdown must release even partially created app state.
        *appstate = &app;
        if (!app.init())
            return SDL_APP_FAILURE;

        // Exclude font loading and UI construction from the first frame interval.
        EngineTime::init();
        return SDL_APP_CONTINUE;
    });
}

/**
 * @brief Handle quit, then dispatch each remaining event as translated input or raw SDL.
 * @param event Borrowed SDL event valid for this callback.
 * @return SDL_APP_SUCCESS on quit, SDL_APP_FAILURE on exception, otherwise SDL_APP_CONTINUE.
 */
SDL_AppResult SDL_AppEvent(void*, SDL_Event* event)
{
    return guardCallback("SDL_AppEvent", [event] {
        if (event->type == SDL_EVENT_QUIT)
            return SDL_APP_SUCCESS;

        if (auto input = Input::translate(*event, Graphics::window()))
            app.handleInput(*input);
        else
            app.handleEvent(*event);
        return SDL_APP_CONTINUE;
    });
}

/**
 * @brief Sample time, collect completions, update, draw and present one frame.
 * @note Completions may request scheduled work for this frame's BeginFrame phase.
 * @note PreRender prepares the canvas lists. EndFrame runs deferred destruction
 * after presentation, so borrowed widget references may expire before the next frame.
 * @return SDL_APP_CONTINUE for another frame or SDL_APP_FAILURE on exception.
 */
SDL_AppResult SDL_AppIterate(void*)
{
    return guardCallback("SDL_AppIterate", [] {
        EngineTime::update();
        Async::completions.collect();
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
    });
}

/**
 * @brief Release app resources before the shared rendering services they depend on.
 * @param appstate Pointer set by SDL_AppInit, or null if startup stopped before app.init().
 * @note SDL cannot receive another result here. Guard each stage so cleanup continues after a throw.
 */
void SDL_AppQuit(void* appstate, SDL_AppResult)
{
    guardCallback("SDL_AppQuit / completions", [] { Async::completions.close(); });
    if (appstate)
        guardCallback("SDL_AppQuit / shutdown", [] { app.shutdown(); });
    if (resourcesStarted)
    {
        resourcesStarted = false;
        guardCallback("SDL_AppQuit / unloadResources", [] { app.unloadResources(); });
    }
    guardCallback("SDL_AppQuit / resources", [] { Framework::resources().shutdown(); });
    guardCallback("SDL_AppQuit / graphics", [] { Graphics::shutdown(); });
}

/** @} */
