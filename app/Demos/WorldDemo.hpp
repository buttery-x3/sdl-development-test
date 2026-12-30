/**
 * @file
 * @brief One-shot console demonstration of ownership and selection across EndFrame.
 * @ingroup app_demos
 */
#pragma once

#include "../../framework/World/Scene2D.hpp"
#include <SDL3/SDL_log.h>
#include <optional>

// One-shot console demonstration of ownership and selection across EndFrame.
namespace Editor
{
    /**
     * @brief Exercise a temporary world without changing the rendered sandbox.
     * @ingroup app_demos
     */
    class WorldDemo
    {
    public:
        /// Retire the first object and capture before the sweep. The second half runs after it.
        void start()
        {
            world.emplace();
            auto& sun = world->create<Framework::Object2D>({
                .object = {.name = "Sun"}, .transform = {.position = {400, 300}}
            });
            world->create<Framework::Object>({.object = {.name = "Playback"}});
            sunID = sun.id();
            selection = sun.handle<Framework::Object2D>();
            if (auto* selected = selection.get())
            {
                selected->transform.rotation = 45;
                SDL_Log("World demo: %u live. %s [%u:%u] rotation %.0f",
                        static_cast<unsigned>(world->count()), selected->name.c_str(), static_cast<unsigned>(selected->id().index),
                        selected->id().generation, selected->transform.rotation);
            }

            sun.destroy();
            const auto pending = Framework::Scene2D::capture(*world);
            const bool skipped = pending.count() == 1 && pending.at(0).typeName() == "Object";
            SDL_Log("World demo: capture before deferred destruction %s", skipped ? "passed" : "FAILED");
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
        /// Verify that the recycled first slot captures last, then release the original world.
        void finish()
        {
            auto& moon = world->create<Framework::Object2D>({.object = {.name = "Moon"}});
            SDL_Log("World demo: after EndFrame sweep, %s [%u:%u], old Sun selection valid: %s",
                    moon.name.c_str(), static_cast<unsigned>(moon.id().index), moon.id().generation, selection ? "yes" : "no");

            auto moonHandle = moon.handle();
            const auto snapshot = Framework::Scene2D::capture(*world);
            const bool reused = moon.id().index == sunID.index && moon.id().generation != sunID.generation;
            stop();
            SDL_Log("World demo: world released, Moon handle valid: %s", moonHandle ? "yes" : "no");

            Framework::World2D preview;
            const auto restored = snapshot.instantiate(preview);
            const bool ordered = reused && !moonHandle && restored.size() == 2 &&
                                 restored[0].get()->name == "Playback" && restored[1].get()->name == "Moon";
            SDL_Log("World demo: creation order after slot reuse %s", ordered ? "passed" : "FAILED");
        }

        std::optional<Framework::World2D> world; ///< Exists only for the demonstration.
        Framework::ObjectID sunID; ///< Original slot and generation for comparison after the sweep.
        Framework::ObjectHandle<Framework::Object2D> selection; ///< Safe across both retirement and slot reuse.
        Scheduling::TaskRegistration afterSweep; ///< One-shot check using the normal frame scheduler.
    };
}
