#pragma once

#include "AppConfig.hpp"
#include <SDL3/SDL_events.h>

namespace Framework
{
    class Application
    {
    public:
        virtual ~Application() = default;

        // Called before the window and rendering resources exist.
        virtual AppConfig configure() const = 0;
        virtual bool init() { return true; }
        virtual void handleEvent(const SDL_Event&) {}
        virtual void update() {}
        virtual void render() {}

        // Also called if init() fails partway through.
        virtual void shutdown() {}
    };
}
