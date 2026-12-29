/**
 * @file
 * @brief Target-only text delivery to the focused widget.
 * @ingroup ui
 */
#pragma once

#include "RoutedEvent.hpp"
#include "../../Events/Signal.hpp"

// Only the focused editor receives text. Ancestor shortcuts belong on the keyboard route.
namespace UI
{
    /**
     * @brief Deliver committed text or a composition update to one opted-in widget.
     * @ingroup ui
     * Always in the target phase. consume() marks the application event handled.
     * Copy the UTF-8 bytes before keeping them beyond the callback.
     */
    class TextEvent : public RoutedEvent
    {
        friend class Canvas;

    public:
        const Input::Text& text; ///< Original sample borrowed for this dispatch.

    private:
        /**
         * @brief Borrow a text sample for the active recipient.
         * @param input Original application event.
         * @param text Sample owned by input with bytes borrowed from SDL.
         * @param target Focused widget accepting text.
         */
        TextEvent(Input::Event& input, const Input::Text& text, Widget* target)
            : RoutedEvent(input, target), text(text) {}
    };

    /**
     * @brief Optional text listeners invoked after the target's virtual handler.
     * @ingroup ui
     */
    struct TextEvents
    {
        Events::Signal<TextEvent&> committed; ///< One completed chunk, possibly multiple characters.
        Events::Signal<TextEvent&> editing; ///< Replace or clear the temporary composition.
    };
}
