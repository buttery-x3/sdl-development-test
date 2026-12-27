/**
 * @file
 * @brief Direct notifications of canvas-managed widget state changes.
 * @ingroup ui
 */
#pragma once

#include "../../Events/Signal.hpp"

namespace UI
{
    class Canvas;
    class Widget;

    /// State transitions can occur during layout or destruction without physical input.
    enum class InteractionEventType { PointerEnter, PointerLeave, PointerCaptureCancelled };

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
    };
}
