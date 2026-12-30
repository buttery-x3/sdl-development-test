/**
 * @file
 * @brief Shared single-object selection for the sandbox.
 * @ingroup app_world
 */
#pragma once

#include "../../framework/Events/Signal.hpp"
#include "../../framework/World/World.hpp"
#include <optional>

// Shared single-object selection for the sandbox.
namespace Editor
{
    /**
     * @brief Remember one world object independently of how it was chosen or drawn.
     * @ingroup app_world
     * @code
     * selection.select(renderer.hitTest(world.renderScene(), point));
     * selection.select(camera.handle());
     * selection.clear();
     * @endcode
     */
    class ObjectSelection
    {
    public:
        Events::Signal<> changed; ///< Emitted after a change. Listeners read get() for the new object.

        /**
         * @brief Select any live object, or clear on a missed hit. Repeated picks are silent.
         * @tparam T Object or a derived type, including Visual2D from hit testing.
         * @param candidate Non-owning handle from the issuing world.
         */
        template<typename T>
        void select(const Framework::ObjectHandle<T>& candidate)
        {
            Framework::Object* object = candidate.get();
            if (!object)
            {
                clear();
                return;
            }
            if (object == get())
                return;

            current = object->handle();
            changed.emit();
        }

        /// Clear an active or expired selection and notify listeners once.
        void clear()
        {
            if (!current)
                return;
            current.reset();
            changed.emit();
        }

        /// @return Borrowed object for immediate use, or nullptr on retirement or world teardown.
        Framework::Object* get() const { return current ? current->get() : nullptr; }

        /// Called by App::update to announce expiration even when no new input arrives.
        void refresh()
        {
            if (current && !get())
                clear();
        }

    private:
        /// An engaged but expired handle distinguishes unreported retirement from an explicit clear.
        std::optional<Framework::ObjectHandle<Framework::Object>> current;
    };
}
