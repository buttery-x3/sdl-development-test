/**
 * @file
 * @brief A single input sample and its application-level consumption state.
 * @ingroup input
 */
#pragma once

#include "Key.hpp"
#include "Pointer.hpp"
#include "Text.hpp"
#include <optional>
#include <variant>

/** @defgroup input Input
 *  @brief Translate SDL events, track physical input and dispatch synchronous application events.
 */

/// Host input samples and consumption state shared by application and UI handlers.
/// @ingroup input
namespace Input
{
    /**
     * @brief Host transitions relevant to input, independent of individual widget states.
     * @ingroup input
     */
    enum class WindowAction { PointerEnter, PointerLeave, FocusGained, FocusLost, Hidden };

    /**
     * @brief A host transition can restore hover without generating a physical move.
     * @ingroup input
     */
    struct Window
    {
        WindowAction action; ///< Transition reported by SDL.
        std::optional<SDL_FPoint> position = {}; ///< Current host position on entry or refocus over this window.
    };

    /**
     * @ingroup input
     * @brief Own exactly one input sample for synchronous routing.
     * Callers decide when to check handled(). Consumption never changes polling
     * or interrupts a widget route already in progress.
     * @code
     * canvas->handleInput(event);
     * if (!event.handled())
     *     if (const auto* key = event.get<Input::Key>())
     *         handleShortcut(*key);
     * @endcode
     */
    class Event
    {
    public:
        /// Supported inputs share a single, allocation-free storage slot.
        using Sample = std::variant<Pointer, Key, Text, Window>;

        /**
         * @brief Start an unhandled event.
         * @param sample Input data copied into the event. Text still borrows the host's UTF-8 bytes.
         */
        explicit Event(Sample sample) : data(sample) {}

        /**
         * @brief Inspect the original sample without modifying it.
         * @tparam T Pointer, Key, Text or Window.
         * @return Borrowed data valid for this dispatch, or nullptr for a different kind.
         */
        template<typename T>
        const T* get() const { return std::get_if<T>(&data); }

        /// Mark this event as used for subsequent application routing.
        void consume() { consumed = true; }
        /// @return Whether any recipient has consumed this event.
        bool handled() const { return consumed; }

    private:
        Sample data; ///< Original host input shared by every recipient.
        bool consumed = false; ///< Independent of UI propagation.
    };
}
