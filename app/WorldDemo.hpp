/**
 * @file
 * @brief One-shot console demonstration of ownership and selection across EndFrame.
 * @ingroup sandbox
 */
#pragma once

#include "../framework/World/World2D.hpp"
#include <SDL3/SDL_log.h>
#include <optional>

/**
 * @brief Exercise a temporary world without changing the rendered sandbox.
 * @ingroup sandbox
 */
class WorldDemo
{
public:
    /// Create two objects and retire one. Queue the second half after the world's own sweep.
    void start()
    {
        world.emplace();
        world->create<Framework::Object>({.name = "Playback"});
        auto& sun = world->create<Framework::Object2D>({
            .name = "Sun", .transform = {.position = {400, 300}}, .zIndex = 10
        });
        selection = sun.handle<Framework::Object2D>();
        if (auto* selected = selection.get())
        {
            selected->transform.rotation = 45;
            SDL_Log("World demo: %u live. %s [%u:%u] rotation %.0f, Z %d",
                    static_cast<unsigned>(world->count()), selected->name.c_str(), static_cast<unsigned>(selected->id().index),
                    selected->id().generation, selected->transform.rotation, selected->zIndex());
        }

        sun.destroy();
        SDL_Log("World demo: %u live. Sun pending: %s, selection valid: %s",
                static_cast<unsigned>(world->count()), sun.isPendingDestruction() ? "yes" : "no", selection ? "yes" : "no");

        // EndFrame executes requests in queue order. The world requested its sweep first.
        afterSweep = Scheduling::registerTask({"World demo", Scheduling::Phase::EndFrame},
                                              this, &WorldDemo::finish);
        afterSweep.request();
    }

    /// Cancel a pending demonstration if the application shuts down before its first EndFrame.
    void stop()
    {
        afterSweep.reset();
        world.reset();
    }

private:
    /// Demonstrate slot reuse, then destroy the world while a live handle still exists.
    void finish()
    {
        auto& moon = world->create<Framework::Object2D>({.name = "Moon"});
        SDL_Log("World demo: after EndFrame sweep, %s [%u:%u], old Sun selection valid: %s",
                moon.name.c_str(), static_cast<unsigned>(moon.id().index), moon.id().generation, selection ? "yes" : "no");

        auto moonHandle = moon.handle();
        stop();
        SDL_Log("World demo: world released, Moon handle valid: %s", moonHandle ? "yes" : "no");
    }

    std::optional<Framework::World2D> world; ///< Exists only for the demonstration.
    Framework::ObjectHandle<Framework::Object2D> selection; ///< Safe across both retirement and slot reuse.
    Scheduling::TaskRegistration afterSweep; ///< One-shot check using the normal frame scheduler.
};
