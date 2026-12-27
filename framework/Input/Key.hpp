/**
 * @file
 * @brief Physical keyboard events and their layout-dependent key codes.
 * @ingroup input
 */
#pragma once

#include <SDL3/SDL_keycode.h>

namespace Input
{
    /** @addtogroup input
     *  @{
     */

    /// Repeated presses are Down events marked with Key::repeat.
    enum class KeyAction { Down, Up };

    /// One keyboard transition. Typed text is a separate input stream.
    struct Key
    {
        KeyAction action; ///< Press or release.
        SDL_Scancode scancode; ///< Physical location used by polling.
        SDL_Keycode code; ///< Layout-dependent key for commands.
        SDL_Keymod modifiers; ///< SDL modifier flags at the time of the event.
        bool repeat; ///< True for operating-system key repeats.
    };

    /** @} */
}
