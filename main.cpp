
// Codex GUI read/write test.
// VS Code write check: this comment was added by Codex.
#define SDL_MAIN_USE_CALLBACKS 1

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "framework/EngineTime.hpp"

// Application resources shared between callbacks.
static SDL_Window* window = nullptr;
static SDL_Renderer* renderer = nullptr;
static SDL_FRect rectangle = {350, 250, 100, 100};
static bool dragging = false;
static SDL_FPoint grabOffset = {};

// Called once when the application starts.
SDL_AppResult SDL_AppInit(void** appstate, int argc, char* argv[])
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        SDL_Log("SDL initialization failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!SDL_CreateWindowAndRenderer(
        "Toaster Sandbox", 800, 600, 0, &window, &renderer))
    {
        SDL_Log("Window creation failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    SDL_SetRenderVSync(renderer, 1);

	//initiate timer framework
    EngineTime::init();

    return SDL_APP_CONTINUE;
}

	// Called whenever an application event occurs.
	SDL_AppResult SDL_AppEvent(void* appstate, SDL_Event* event)
{
	if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
	event->button.button == SDL_BUTTON_LEFT)
	{
		const SDL_FPoint mouse = {event->button.x, event->button.y};
		if (SDL_PointInRectFloat(&mouse, &rectangle))
		{
			dragging = true;
			grabOffset = {mouse.x - rectangle.x, mouse.y - rectangle.y};
		}
	}
	else if (event->type == SDL_EVENT_MOUSE_MOTION && dragging)
	{
		rectangle.x = event->motion.x - grabOffset.x;
		rectangle.y = event->motion.y - grabOffset.y;
	}
	else if (event->type == SDL_EVENT_MOUSE_BUTTON_UP &&
			event->button.button == SDL_BUTTON_LEFT)
	{
		dragging = false;
	}

    if (event->type == SDL_EVENT_QUIT)
        return SDL_APP_SUCCESS;

    return SDL_APP_CONTINUE;
}

// Called repeatedly to update and render the application.
SDL_AppResult SDL_AppIterate(void* appstate)
{
    if (EngineTime::update())
    {
		//%.2f means display a floating-point number with two decimal places.
        SDL_Log("Delta: %.2f ms | FPS: %.2f | Runtime: %.2f s",
                EngineTime::deltaTime() * 1000.0, EngineTime::fps(), EngineTime::runtime());
    }

    SDL_SetRenderDrawColor(renderer, 20, 25, 35, 255);
    SDL_RenderClear(renderer);

    SDL_SetRenderDrawColor(renderer, 255, 150, 50, 255);
    SDL_RenderFillRect(renderer, &rectangle);

    SDL_RenderPresent(renderer);

    return SDL_APP_CONTINUE;
}

// Called when the application shuts down.
void SDL_AppQuit(void* appstate, SDL_AppResult result)
{
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
}
