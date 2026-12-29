/**
 * @file
 * @brief Translate SDL events and poll the single host window's input state.
 * @ingroup input
 */
#pragma once

#include "Event.hpp"
#include <SDL3/SDL.h>
#include <bitset>

// Translation updates polling state before dispatch. Clear transient key edges at the end of the frame.
namespace Input
{
    /// Physical input state shared by translation and polling for the host window.
    /// @ingroup input
    namespace Internal
    {
        using Keys = std::bitset<SDL_SCANCODE_COUNT>; ///< One flag per physical key.
        inline Keys held; ///< Physical keys currently down in this window.
        inline Keys pressed; ///< Fresh presses since the last EndFrame.
        inline Keys released; ///< Releases since the last EndFrame, including focus loss.
        inline SDL_FPoint position = {}; ///< Last known host coordinates, retained on leave.

        /**
         * @param key SDL physical key identifier.
         * @return Whether this key has a usable polling slot.
         */
        inline bool known(SDL_Scancode key)
        {
            return key > SDL_SCANCODE_UNKNOWN && key < SDL_SCANCODE_COUNT;
        }

        /**
         * @brief Record both edges of a short tap, even between adjacent updates.
         * @param key Physical key transition, including repeats.
         */
        inline void record(const Key& key)
        {
            const auto index = key.scancode;
            if (!known(index))
                return;
            const bool down = key.action == KeyAction::Down;
            if (down && !held[index] && !key.repeat)
                pressed.set(index);
            if (!down && held[index])
                released.set(index);
            held[index] = down;
        }
    }

    /** @addtogroup input
     *  @{
     */

    /**
     * @brief Enable committed text and composition events on the main thread.
     * @param window Borrowed host window. Pair a successful start with stopTextInput().
     * @return True on success, otherwise SDL_GetError() describes the failure.
     */
    inline bool startTextInput(SDL_Window* window) { return SDL_StartTextInput(window); }

    /**
     * @brief Discard an unfinished composition when transferring text focus.
     * @param window Host window whose text session stays active.
     * @return Whether SDL cleared the composition.
     */
    inline bool clearComposition(SDL_Window* window) { return SDL_ClearComposition(window); }

    /**
     * @brief End text entry without changing physical key polling.
     * @param window Host window passed to startTextInput().
     * @return Whether SDL stopped text input.
     */
    inline bool stopTextInput(SDL_Window* window) { return SDL_StopTextInput(window); }

    /// @return Last pointer position in host coordinates, initially (0, 0).
    inline SDL_FPoint pointerPosition() { return Internal::position; }

    /**
     * @param key Physical SDL scancode.
     * @return True while held, independently of event consumption.
     */
    inline bool isKeyDown(SDL_Scancode key) { return Internal::known(key) && Internal::held[key]; }

    /**
     * @param key Physical SDL scancode.
     * @return True on a fresh press this frame. Repeats never add a press.
     */
    inline bool wasKeyPressed(SDL_Scancode key) { return Internal::known(key) && Internal::pressed[key]; }

    /**
     * @param key Physical SDL scancode.
     * @return True if released this frame, including held keys cleared on focus loss.
     */
    inline bool wasKeyReleased(SDL_Scancode key) { return Internal::known(key) && Internal::released[key]; }

    /// Clear transient edges after all frame callbacks. Keep held keys and pointer position.
    inline void endFrame()
    {
        Internal::pressed.reset();
        Internal::released.reset();
    }

    /**
     * @brief Update polling before delivering a translated event to Application::handleInput.
     * @param source Borrowed SDL event from the single host window, processed exactly once.
     * @param window Host window used to check mouse focus when keyboard focus returns.
     * @return One event for immediate dispatch, or no value for the raw SDL fallback.
     */
    inline std::optional<Event> translate(const SDL_Event& source, SDL_Window* window)
    {
        auto pointer = [](Pointer sample) {
            Internal::position = sample.position;
            return Event(sample);
        };
        switch (source.type)
        {
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
            case SDL_EVENT_MOUSE_BUTTON_UP:
                return pointer({source.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? PointerAction::Down : PointerAction::Up,
                                {source.button.x, source.button.y}, source.button.button, source.button.clicks});
            case SDL_EVENT_MOUSE_MOTION:
                return pointer({PointerAction::Move, {source.motion.x, source.motion.y}});
            case SDL_EVENT_MOUSE_WHEEL:
            {
                const float sign = source.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.f : 1.f;
                return pointer({.action = PointerAction::Scroll, .position = {source.wheel.mouse_x, source.wheel.mouse_y},
                                .scroll = {source.wheel.x * sign, source.wheel.y * sign}});
            }
            case SDL_EVENT_KEY_DOWN:
            case SDL_EVENT_KEY_UP:
            {
                const Key key{source.type == SDL_EVENT_KEY_DOWN ? KeyAction::Down : KeyAction::Up,
                              source.key.scancode, source.key.key, source.key.mod, source.key.repeat};
                Internal::record(key);
                return Event(key);
            }
            case SDL_EVENT_TEXT_INPUT:
                return Event(Text{TextAction::Committed, source.text.text ? source.text.text : ""});
            case SDL_EVENT_TEXT_EDITING:
                return Event(Text{TextAction::Editing, source.edit.text ? source.edit.text : "",
                                  source.edit.start, source.edit.length});
            case SDL_EVENT_WINDOW_MOUSE_LEAVE:
                return Event(Window{WindowAction::PointerLeave});
            case SDL_EVENT_WINDOW_HIDDEN:
            case SDL_EVENT_WINDOW_FOCUS_LOST:
                Internal::released |= Internal::held;
                Internal::held.reset();
                return Event(Window{source.type == SDL_EVENT_WINDOW_HIDDEN ? WindowAction::Hidden : WindowAction::FocusLost});
            case SDL_EVENT_WINDOW_MOUSE_ENTER:
            case SDL_EVENT_WINDOW_FOCUS_GAINED:
            {
                const bool entering = source.type == SDL_EVENT_WINDOW_MOUSE_ENTER;
                Window transition{entering ? WindowAction::PointerEnter : WindowAction::FocusGained};
                if (entering || SDL_GetMouseFocus() == window)
                {
                    SDL_GetMouseState(&Internal::position.x, &Internal::position.y);
                    transition.position = Internal::position;
                }
                return Event(transition);
            }
            default:
                return std::nullopt;
        }
    }

    /** @} */
}
