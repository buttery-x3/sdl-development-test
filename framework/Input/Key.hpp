/**
 * @file
 * @brief Physical keyboard events and their layout-dependent key codes.
 * @ingroup input
 */
#pragma once

#include <SDL3/SDL_keycode.h>

// Use key transitions for commands. Read typed characters from the separate text event stream.
namespace Input
{
    /**
     * @brief Repeated presses are Down events marked with Key::repeat.
     * @ingroup input
     */
    enum class KeyAction { Down, Up };

    /**
     * @brief One keyboard transition. Typed text is a separate input stream.
     * @ingroup input
     */
    struct Key
    {
        KeyAction action; ///< Press or release.
        SDL_Scancode scancode; ///< Physical location used by polling.
        SDL_Keycode code; ///< Layout-dependent key for commands.
        SDL_Keymod modifiers; ///< SDL modifier flags at the time of the event.
        bool repeat; ///< True for operating-system key repeats.
    };
}
