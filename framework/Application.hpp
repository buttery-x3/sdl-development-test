/**
 * @file
 * @brief Lifecycle hooks called by the SDL entry point.
 * @ingroup core
 */
#pragma once

#include "AppConfig.hpp"
#include "Input/Event.hpp"
#include <SDL3/SDL_events.h>

/**
 * @defgroup core Application lifecycle
 * @brief Configure the host window and participate in startup, input, frames and shutdown.
 */
namespace Framework
{
    /**
     * @brief Base class for the application driven by main.cpp.
     * @ingroup core
     *
     * Override configure() and the hooks your application needs. SDL can deliver
     * several events between frames. Each frame calls update() before render().
     * Catch recoverable errors locally. An exception reaching the host during startup,
     * input or a frame stops the application with SDL_APP_FAILURE. During quit the host
     * logs each failed cleanup hook and attempts the remaining stages.
     *
     * @code
     * class Demo : public Framework::Application
     * {
     * public:
     *     Framework::AppConfig configure() const override
     *     {
     *         return {.title = "Demo", .width = 960, .height = 540};
     *     }
     * };
     * @endcode
     */
    class Application
    {
    public:
        /// Allows destruction through a base pointer.
        virtual ~Application() = default;

        /**
         * @brief Choose startup settings before graphics resources exist.
         * @return Configuration used to create the window and clear each frame.
         */
        virtual AppConfig configure() const = 0;

        /**
         * @brief Load shared assets after graphics startup and before init().
         * @return True to continue. On false or an exception the host skips init() and
         * calls unloadResources() during SDL_AppQuit, even for a partially loaded collection.
         */
        virtual bool loadResources() { return true; }

        /**
         * @brief Create application state once shared assets are ready.
         * @retval true Start frame processing.
         * @retval false Abort startup and run shutdown() to release partial state.
         */
        virtual bool init() { return true; }

        /**
         * @brief Route translated input after polling state has been updated.
         * @param event Borrowed for this call. Check handled() before fallback actions.
         */
        virtual void handleInput(Input::Event& event) { (void)event; }

        /**
         * @brief Receive SDL events outside the input framework, excluding quit.
         * The event is borrowed for this call. Translated input arrives only via handleInput().
         */
        virtual void handleEvent(const SDL_Event&) {}

        /// Update application state once per frame after EngineTime::update().
        virtual void update() {}

        /// Draw the application between the host's clear and present calls.
        virtual void render() {}

        /**
         * @brief Release application state and all borrowers of shared assets.
         * @note Called even when init() returns false or throws. Allow for partial state.
         */
        virtual void shutdown() {}

        /// Release shared assets after shutdown() or a failed load, before graphics shutdown.
        virtual void unloadResources() {}
    };
}
