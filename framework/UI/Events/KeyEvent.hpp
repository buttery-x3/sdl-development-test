/**
 * @file
 * @brief Keyboard commands routed to the canvas's focused widget.
 * @ingroup ui
 */
#pragma once

#include "RoutedEvent.hpp"
#include "../../Events/Signal.hpp"

// Keyboard commands follow the focused widget route. Text insertion arrives through TextEvent.
namespace UI
{
    /**
     * @brief One physical key transition routed through the focused widget's ancestors.
     * @ingroup ui
     * Consume Tab to override default navigation. Stopping propagation alone keeps
     * that default. Character entry belongs to the separate text input stream.
     */
    class KeyEvent : public RoutedEvent
    {
        friend class Canvas;

    public:
        const Input::Key& key; ///< Borrowed sample, valid only during synchronous dispatch.

    private:
        /**
         * @brief Start a route with the current focus as its fixed target.
         * @param input Application event carrying consumption state.
         * @param key Keyboard sample borrowed from input.
         * @param target Focus owner at dispatch time.
         */
        KeyEvent(Input::Event& input, const Input::Key& key, Widget* target)
            : RoutedEvent(input, target), key(key) {}
    };

    /**
     * @brief Optional keyboard listeners invoked after the corresponding virtual handler.
     * @ingroup ui
     */
    struct KeyboardEvents
    {
        Events::Signal<KeyEvent&> down; ///< Target press, including repeats.
        Events::Signal<KeyEvent&> up; ///< Target release.
        Events::Signal<KeyEvent&> capture; ///< Intercept a descendant's key before the target.
        Events::Signal<KeyEvent&> bubble; ///< Observe a descendant's key after the target.
    };
}
