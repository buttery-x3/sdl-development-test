/**
 * @file
 * @brief Direct notifications of canvas-managed widget state changes.
 * @ingroup ui
 */
#pragma once

#include "../../Events/Signal.hpp"

// Canvas state changes notify one widget directly, including changes caused by layout or retirement.
namespace UI
{
    class Canvas;
    class Widget;

    /**
     * @brief State transitions can occur during layout or destruction without physical input.
     * @ingroup ui
     */
    enum class InteractionEventType { PointerEnter, PointerLeave, PointerCaptureCancelled, FocusGained, FocusLost };

    /**
     * @brief Why logical keyboard focus changed. None is reserved for unrelated interactions.
     * @ingroup ui
     */
    enum class FocusReason { None, Pointer, Tab, Programmatic, Destruction };

    /**
     * @brief Notify one widget after the canvas has changed its state.
     * @ingroup ui
     * No propagation or consumption. References are valid only during the notification.
     */
    struct InteractionEvent
    {
        InteractionEventType type; ///< State transition that just occurred.
        Canvas& canvas; ///< Owning canvas, including its last known pointer position.
        Widget& target; ///< Recipient, possibly awaiting deferred destruction.
        FocusReason focusReason = FocusReason::None; ///< Same cause for both sides of a focus transfer.
    };

    /**
     * @brief Target-only signals sent after the widget's virtual interaction handler.
     * @ingroup ui
     */
    struct InteractionEvents
    {
        Events::Signal<InteractionEvent&> pointerEnter; ///< Widget joined the physical hover path.
        Events::Signal<InteractionEvent&> pointerLeave; ///< Widget left the physical hover path.
        Events::Signal<InteractionEvent&> captureCancelled; ///< Capture ended without a matching release.
        Events::Signal<InteractionEvent&> focusGained; ///< Target now has logical keyboard focus.
        Events::Signal<InteractionEvent&> focusLost; ///< Target relinquished focus before the next gain.
    };
}
