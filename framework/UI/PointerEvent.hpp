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
    enum class PointerEventType { Down, Up, Move, Enter, Leave, Cancel };

    /** @brief Pointer state shared by a canvas and its active dispatch.
     *  @ingroup ui
     */
    namespace Internal
    {
        /// One mouse capture per canvas, tied to the button that started it.
        struct PointerCapture
        {
            Widget* owner = nullptr; ///< Borrowed widget receiving captured input.
            Uint8 button = 0;        ///< SDL button whose release ends capture.
        };
    }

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
        /// Routed widget, possibly the capture owner rather than the physical hit.
        Widget* const target;
        /// Position relative to the canvas origin.
        const SDL_FPoint position;
        /// SDL button number, or zero for motion and hover changes.
        const Uint8 button;
        /// Number of consecutive clicks reported by SDL.
        const Uint8 clicks;

        /// @return Phase currently being dispatched.
        EventPhase phase() const { return stage; }
        /// @return Widget currently handling the event.
        Widget* currentTarget() const { return current; }
        /// @return Position relative to the current widget's top-left corner.
        SDL_FPoint localPosition() const { return local; }

        /**
         * @brief Claim movement and the matching release during a direct press.
         * @return True on success. A different active capture cannot be stolen.
         */
        bool capturePointer();
        /// End the current widget's capture early. Matching release also ends it automatically.
        void releasePointer();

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
        /**
         * @brief Create one event for Canvas to reuse along a synchronous route.
         * @param capture Borrowed canvas capture state shared across events.
         * @param type Input or transition being dispatched.
         * @param target Destination selected before the route begins.
         * @param position Pointer relative to the canvas origin.
         * @param button SDL button number or zero for movement and hover.
         * @param clicks SDL click count or zero for non-button events.
         */
        PointerEvent(Internal::PointerCapture& capture, PointerEventType type, Widget* target, SDL_FPoint position,
                     Uint8 button, Uint8 clicks)
            : type(type), target(target), position(position), button(button), clicks(clicks), capture(capture) {}

        Internal::PointerCapture& capture; ///< Canvas-owned state changed by capturePointer() and releasePointer().
        EventPhase stage = EventPhase::Target; ///< Phase selected for the current visit.
        Widget* current = nullptr; ///< Borrowed recipient set before invoking its handlers.
        SDL_FPoint local = {}; ///< Pointer relative to the current recipient.
        bool stopped = false; ///< Skip further widgets after finishing this visit.
        bool immediateStopped = false; ///< Also skip remaining listeners on this recipient.
    };

    /**
     * @brief Optional application listeners, called after the widget's virtual handler.
     * @ingroup ui
     */
    struct PointerEvents
    {
        /// Direct presses on this widget only.
        Events::Signal<PointerEvent&> down;
        /// Release on this widget, including a captured release outside it.
        Events::Signal<PointerEvent&> up;
        /// Motion routed to this widget by hit testing or capture.
        Events::Signal<PointerEvent&> move;
        /// This widget joined the physical hover path. Target only.
        Events::Signal<PointerEvent&> enter;
        /// This widget left the physical hover path. Target only.
        Events::Signal<PointerEvent&> leave;
        /// Capture was interrupted. Clear pressed or drag state without activating.
        Events::Signal<PointerEvent&> cancel;
        /// Observe or intercept descendant input before it reaches the target.
        Events::Signal<PointerEvent&> capture;
        /// React to descendant input after the target unless propagation stopped.
        Events::Signal<PointerEvent&> bubble;
    };
}
