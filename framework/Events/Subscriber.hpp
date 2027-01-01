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

        /// End all retained and tracked subscriptions early. Untracked connections are unaffected.
        void disconnectSubscriptions() { subscriptions.reset(); }

    public:
        /**
         * @brief Observe the current subscription lifetime without retaining the recipient.
         * @ingroup events
         * Use on the signal thread when registering a callback before its sender is known.
         * Disconnecting the group permanently expires earlier observers.
         */
        class Observer
        {
            friend class Subscriber;

        public:
            /// @return Borrowed recipient for immediate use, or nullptr after cleanup.
            Subscriber* get() const { return lifetime.expired() ? nullptr : owner; }

        private:
            /// @param recipient Stable subscriber with an allocated connection group.
            explicit Observer(Subscriber& recipient) : owner(&recipient), lifetime(recipient.subscriptions) {}

            Subscriber* owner; ///< Valid only while the observed group exists.
            std::weak_ptr<ConnectionGroup> lifetime; ///< Never delays subscription cleanup.
        };

        /// @return A weak observer for late binding, invalidated by disconnectSubscriptions() or destruction.
        Observer observe()
        {
            ensureGroup();
            return Observer(*this);
        }

        /**
         * @brief Let either this subscriber or the caller cancel one registration.
         * @param connection Listener to disconnect during subscriber cleanup.
         * @return Keep this handle alive for individual control. Dropping it also cancels delivery.
         * @note Both handles observe the same signal-local ID. Neither keeps the sender alive.
         */
        [[nodiscard]] Connection track(Connection connection)
        {
            if (auto owner = connection.registry.lock())
                retain(Connection(owner, connection.id));
            return connection;
        }

        /**
         * @brief Retain a listener for this owner's lifetime.
         * @param connection A newly registered callback, cancelled automatically if storage fails.
         */
        void retain(Connection connection)
        {
            if (!connection.connected())
                return;
            ensureGroup();
            subscriptions->add(std::move(connection));
        }

    private:
        /// Allocate the cancellation group only when a subscription or observer needs it.
        void ensureGroup()
        {
            if (!subscriptions)
                subscriptions = std::make_shared<ConnectionGroup>();
        }

        std::shared_ptr<ConnectionGroup> subscriptions; ///< Sole strong reference, also observed by late bindings.
    };
}
