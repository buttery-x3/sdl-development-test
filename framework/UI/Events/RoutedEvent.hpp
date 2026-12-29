/**
 * @file
 * @brief Targeting, propagation and consumption shared by routed UI input.
 * @ingroup ui
 */
#pragma once

#include "../../Input/Event.hpp"

// A route tracks propagation between widgets separately from consumption of the underlying input.
namespace UI
{
    class Widget;

    /**
     * @brief Ancestors on the way in, the target, then ancestors on the way out.
     * @ingroup ui
     */
    enum class RoutePhase { Capture, Target, Bubble };

    /**
     * @brief One synchronous widget route borrowing an application input event.
     * @ingroup ui
     * Consumption affects later application handlers. Propagation affects only this route.
     * @warning Do not retain an event or its borrowed data beyond the callback.
     */
    class RoutedEvent
    {
        friend class Canvas;

    public:
        Widget* const target; ///< Original destination, fixed throughout dispatch.
        /// @return Phase currently being dispatched.
        RoutePhase phase() const { return stage; }
        /// @return Widget currently handling the event.
        Widget* currentTarget() const { return current; }

        /// Mark the original input as handled without interrupting propagation.
        void consume() { input.consume(); }
        /// @return Whether the original input has been consumed.
        bool handled() const { return input.handled(); }
        /// Finish this widget's listeners, then skip the rest of the route.
        void stopPropagation() { stopped = true; }
        /// Skip remaining listeners on this widget and the rest of the route.
        void stopImmediatePropagation() { stopped = immediateStopped = true; }
        /// @return Whether subsequent widgets must be skipped.
        bool propagationStopped() const { return stopped; }
        /// @return Whether subsequent listeners on this recipient must also be skipped.
        bool immediatePropagationStopped() const { return immediateStopped; }

    protected:
        /**
         * @brief Begin routing one borrowed application event.
         * @param input Source shared by all recipients.
         * @param target Widget chosen by the canvas.
         */
        RoutedEvent(Input::Event& input, Widget* target) : target(target), input(input) {}

    private:
        Input::Event& input; ///< Application event valid for this synchronous route.
        RoutePhase stage = RoutePhase::Target; ///< Phase selected for the current visit.
        Widget* current = nullptr; ///< Borrowed recipient set before invoking its handlers.
        bool stopped = false; ///< Skip further widgets after finishing this visit.
        bool immediateStopped = false; ///< Also skip remaining listeners on this recipient.
    };
}
