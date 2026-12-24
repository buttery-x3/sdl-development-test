/**
 * @file
 * @brief Pointer input routed through a canvas widget hierarchy.
 * @ingroup ui
 */
#pragma once

#include "../Events/Signal.hpp"
#include <SDL3/SDL.h>

namespace UI
{
    class Widget;

    /// Kind of input received by a pointer handler.
    enum class PointerEventType { Down };

    /// Ancestors on the way in, the hit widget, then ancestors on the way out.
    enum class EventPhase { Capture, Target, Bubble };

    /**
     * @brief Shared state for one synchronous pointer dispatch.
     * @ingroup ui
     * @warning Borrowed for the duration of the callback. Do not retain this event.
     */
    class PointerEvent
    {
    public:
        /// Kind of input, shared across all phases.
        const PointerEventType type;
        /// Original hit widget, unchanged throughout dispatch.
        Widget* const target;
        /// Position relative to the canvas origin.
        const SDL_FPoint position;
        /// SDL button number, for example SDL_BUTTON_LEFT.
        const Uint8 button;
        /// Number of consecutive clicks reported by SDL.
        const Uint8 clicks;

        /// @return Phase currently being dispatched.
        EventPhase phase() const { return stage; }
        /// @return Widget currently handling the event.
        Widget* currentTarget() const { return current; }
        /// @return Position relative to the current widget's top-left corner.
        SDL_FPoint localPosition() const { return local; }

        /// Finish this widget's listeners, then skip the rest of the route.
        void stopPropagation() { stopped = true; }
        /// Skip remaining listeners on this widget and the rest of the route.
        void stopImmediatePropagation() { stopped = immediateStopped = true; }
        /// @return True if the next widget must be skipped.
        bool propagationStopped() const { return stopped; }
        /// @return True if the next listener must also be skipped.
        bool immediatePropagationStopped() const { return immediateStopped; }

    private:
        friend class Canvas;
        PointerEvent(PointerEventType type, Widget* target, SDL_FPoint position,
                     Uint8 button, Uint8 clicks)
            : type(type), target(target), position(position), button(button), clicks(clicks) {}

        EventPhase stage = EventPhase::Target;
        Widget* current = nullptr;
        SDL_FPoint local = {};
        bool stopped = false;
        bool immediateStopped = false;
    };

    /**
     * @brief Optional application listeners, called after the widget's virtual handler.
     * @ingroup ui
     */
    struct PointerEvents
    {
        /// Direct presses on this widget only.
        Events::Signal<PointerEvent&> down;
        /// Observe or intercept descendant input before it reaches the target.
        Events::Signal<PointerEvent&> capture;
        /// React to descendant input after the target unless propagation stopped.
        Events::Signal<PointerEvent&> bubble;
    };
}
