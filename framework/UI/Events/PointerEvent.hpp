/**
 * @file
 * @brief Pointer input routed through a canvas widget hierarchy.
 * @ingroup ui
 */
#pragma once

#include "RoutedEvent.hpp"
#include "../../Events/Signal.hpp"
#include <SDL3/SDL.h>

// Routing adds widget coordinates and capture requests to a physical pointer sample.
namespace UI
{
    /** @brief Pointer state shared by a canvas and its active dispatch.
     *  @ingroup ui
     */
    namespace Internal
    {
        /// One mouse capture per canvas, tied to the button that started it.
        /// @ingroup ui
        struct PointerCapture
        {
            Widget* owner = nullptr; ///< Borrowed widget receiving captured input.
            Uint8 button = 0;        ///< SDL button whose release ends capture.
        };
    }

    /**
     * @brief Shared state for one synchronous pointer dispatch.
     * @ingroup ui
     * @warning Borrowed for the duration of the callback. Do not retain this event.
     */
    class PointerEvent : public RoutedEvent
    {
    public:
        const Input::Pointer& pointer; ///< Original host coordinates, action, button, clicks and scroll.
        /// @return Position relative to the canvas origin at the start of this route.
        SDL_FPoint canvasPosition() const { return position; }
        /// @return Position relative to the current widget's top-left corner.
        SDL_FPoint localPosition() const { return local; }

        /**
         * @brief Claim movement and the matching release during a direct press.
         * @return True on success. A different active capture cannot be stolen.
         */
        bool capturePointer();
        /// End the current widget's capture early. Matching release also ends it automatically.
        void releasePointer();

    private:
        friend class Canvas;

        /**
         * @brief Borrow a pointer sample throughout a synchronous widget route.
         * @param capture Shared canvas capture state.
         * @param input Event holding the pointer sample.
         * @param pointer Original sample borrowed from input.
         * @param target Destination chosen before dispatch.
         * @param position Position relative to the canvas origin.
         */
        PointerEvent(Internal::PointerCapture& capture, Input::Event& input, const Input::Pointer& pointer,
                     Widget* target, SDL_FPoint position)
            : RoutedEvent(input, target), pointer(pointer), capture(capture), position(position) {}

        Internal::PointerCapture& capture; ///< Canvas-owned capture state.
        const SDL_FPoint position; ///< Canvas coordinates fixed for this dispatch.
        SDL_FPoint local = {}; ///< Position relative to the current recipient.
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
        /// Wheel motion over this widget.
        Events::Signal<PointerEvent&> scroll;
        /// Observe or intercept descendant input before it reaches the target.
        Events::Signal<PointerEvent&> capture;
        /// React to descendant input after the target unless propagation stopped.
        Events::Signal<PointerEvent&> bubble;
    };
}
