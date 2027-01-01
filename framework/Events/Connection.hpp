/**
 * @file
 * @brief Lifetime management for synchronous signal listeners.
 * @ingroup events
 */
#pragma once

#include <cstdint>
#include <memory>
#include <utility>

/** @defgroup events Signals and connections
 *  @brief Notify listeners synchronously on the calling thread.
 */

/**
 * @brief Application and framework notifications independent of SDL input.
 * @ingroup events
 */
namespace Events
{
    /** @brief Shared implementation of listener cancellation.
     *  @ingroup events
     */
    namespace Internal
    {
        /// Common cancellation interface so all signal signatures use the same Connection.
        /// @ingroup events
        struct Registry
        {
            /// Release the concrete registry through its cancellation interface.
            virtual ~Registry() = default;
            /**
             * @param id Registration ID local to this signal.
             * @return False once either the caller or a tracking subscriber has disconnected it.
             */
            virtual bool contains(std::uint64_t id) const = 0;
            /**
             * @brief Release a listener when its connection ends.
             * @param id Registration ID local to this signal.
             */
            virtual void remove(std::uint64_t id) = 0;
        };
    }

    /**
     * @brief Keep this move-only handle alive to keep one listener registered.
     * @ingroup events
     *
     * Store it on the listening object. Destruction, reassignment or disconnect()
     * cancels future calls. Destroying the signal first also ends the connection.
     */
    class Connection
    {
    public:
        /// Start disconnected, ready for assignment.
        Connection() = default;

        /// Release the listener even when leaving a scope early.
        ~Connection() { disconnect(); }

        /// Transfer the registration, leaving the source disconnected.
        Connection(Connection&&) noexcept = default;

        /**
         * @brief Disconnect the previous listener and take over another.
         * @param other Connection to transfer.
         * @return This handle.
         */
        Connection& operator=(Connection&& other) noexcept
        {
            if (this != &other)
            {
                disconnect();
                registry = std::move(other.registry);
                id = other.id;
            }
            return *this;
        }

        /// @return True while the signal exists and the listener is still registered.
        bool connected() const
        {
            auto owner = registry.lock();
            return owner && owner->contains(id);
        }

        /// Cancel future calls, including a pending turn in the current emission.
        void disconnect()
        {
            auto owner = registry.lock();
            registry.reset();
            if (owner)
                owner->remove(id);
        }

    private:
        template<typename... Args> friend class Signal;
        friend class Subscriber;

        /**
         * @brief Bind a cancellation handle without extending the signal's lifetime.
         * @param owner Signal registry that owns the new listener.
         * @param id Listener key within that registry.
         */
        Connection(const std::shared_ptr<Internal::Registry>& owner, std::uint64_t id)
            : registry(owner), id(id) {}

        /// Expires when the signal releases its registry or this handle disconnects.
        std::weak_ptr<Internal::Registry> registry;
        /// Listener key meaningful only while the weak registry reference is live.
        std::uint64_t id = 0;
    };
}
