/**
 * @file
 * @brief Stable owner for subscriptions to one or more signals.
 * @ingroup events
 */
#pragma once

#include "ConnectionGroup.hpp"
#include <memory>

// Signals borrow their listener. The subscriber owns only the cancellation handles.
namespace Events
{
    /**
     * @brief Derive from Subscriber to own listeners registered with Signal::subscribe().
     * @ingroup events
     * The owner stays at a fixed address. Destruction releases all remaining subscriptions.
     * @warning Base destruction follows derived member destruction. If teardown can emit
     * signals, disconnect before releasing state used by callbacks. Canvas does this for
     * attached widgets. Avoid callbacks into partially constructed objects during unwinding.
     */
    class Subscriber
    {
        template<typename... Args> friend class Signal;

    public:
        /// Callbacks can borrow this address, so subscribers cannot be copied or moved.
        Subscriber(const Subscriber&) = delete;
        /// Prevent replacing an owner with registered listeners.
        Subscriber& operator=(const Subscriber&) = delete;

    protected:
        /// Start with no allocated listener storage.
        Subscriber() = default;
        /// Release any remaining handles, including when construction fails.
        ~Subscriber() = default;

        /// End all managed subscriptions early, leaving independent connect() handles untouched.
        void disconnectSubscriptions() { subscriptions.reset(); }

    private:
        /**
         * @brief Retain a listener for this owner's lifetime.
         * @param connection A newly registered callback, cancelled automatically if storage fails.
         */
        void retain(Connection connection)
        {
            if (!connection.connected())
                return;
            if (!subscriptions)
                subscriptions = std::make_unique<ConnectionGroup>();
            subscriptions->add(std::move(connection));
        }

        std::unique_ptr<ConnectionGroup> subscriptions; ///< Allocated on the first live subscription.
    };
}
