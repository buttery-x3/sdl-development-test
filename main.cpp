
// Codex GUI read/write test.
// VS Code write check: this comment was added by Codex.
#define SDL_MAIN_USE_CALLBACKS 1

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <string>

#include "framework/EngineTime.hpp"

// Application resources shared between callbacks.
static SDL_Window* window = nullptr;
static SDL_Renderer* renderer = nullptr;
static TTF_TextEngine* textEngine = nullptr;
static TTF_Font* font = nullptr;
static TTF_Text* sampleText = nullptr;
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

    if (!TTF_Init())
    {
        SDL_Log("SDL_ttf initialization failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    textEngine = TTF_CreateRendererTextEngine(renderer);
    if (!textEngine)
    {
        SDL_Log("Text engine creation failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    std::string fontPath = "assets/fonts/IBMPlexMono-Regular.ttf";

    // Resolve assets relative to the executable, even when launched from another folder.
    if (const char* basePath = SDL_GetBasePath())
        fontPath.insert(0, basePath);
	
    font = TTF_OpenFont(fontPath.c_str(), 20);
    if (!font)
    {
        SDL_Log("Failed to open %s: %s", fontPath.c_str(), SDL_GetError());
        return SDL_APP_FAILURE;
    }

    sampleText = TTF_CreateText(textEngine, font, "Toaster Sandbox | 0123456789 : .", 0);
    if (!sampleText)
    {
        SDL_Log("Text creation failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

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

    if (!TTF_DrawRendererText(sampleText, 20, 20))
    {
        SDL_Log("Text drawing failed: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    SDL_RenderPresent(renderer);

    return SDL_APP_CONTINUE;
}

// Called when the application shuts down.
void SDL_AppQuit(void* appstate, SDL_AppResult result)
{
    if (sampleText)
        TTF_DestroyText(sampleText);
    if (font)
        TTF_CloseFont(font);
    if (textEngine)
        TTF_DestroyRendererTextEngine(textEngine);
    if (TTF_WasInit())
        TTF_Quit();

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
}
