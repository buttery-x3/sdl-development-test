/**
 * @file
 * @brief Hand completed work to the application thread at a predictable frame boundary.
 * @ingroup async
 */
#pragma once

#include <functional>
#include <list>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <utility>

/**
 * @defgroup async Asynchronous completions
 * Platform callbacks submit results here. Only the application thread interacts
 * with the scheduler, signals and application state during delivery.
 */

/**
 * @brief Transfer completed work to the main thread without starting any workers.
 * @ingroup async
 */
namespace Async
{
    /**
     * @brief Single-consumer queue for a host and any number of callback producers.
     * @ingroup async
     *
     * Only Sender::post() may run on other threads. Copy a sender into each
     * external callback before starting the operation. Closing a queue is final.
     */
    class CompletionQueue
    {
        /// Copyable callbacks owned by the queue until delivery or shutdown.
        using Batch = std::list<std::function<void()>>;

        /// Shared only while the host exists or submissions are still in flight.
        struct State
        {
            std::mutex mutex; ///< Protects pending and closed, never held during delivery.
            Batch pending;    ///< Accepted callbacks in submission order.
            bool closed = false; ///< Reject all later submissions once shutdown begins.
        };

    public:
        /**
         * @brief Copyable posting endpoint that can safely outlive its queue.
         * @ingroup async
         */
        class Sender
        {
        public:
            /**
             * @brief Submit a completion from any thread without calling it inline.
             * @tparam Callback Copyable callable taking no arguments.
             * @param callback Own the result by value. Borrowed platform data must
             * be copied first. Check receiver lifetime on delivery before using it.
             * @return True on acceptance. False for a closed or expired queue,
             * an empty function or a failure to store the callback.
             * @note Captures may be destroyed on the caller's thread on failure.
             * Exceptions while preparing arguments before post() still belong to the caller.
             */
            template<class Callback>
            [[nodiscard]] bool post(Callback&& callback) const noexcept
            {
                try
                {
                    auto target = state.lock();
                    if (!target)
                        return false;

                    // Construct and release user-owned captures outside the lock.
                    Batch entry;
                    if (!entry.emplace_back(std::forward<Callback>(callback)))
                        return false;

                    std::lock_guard lock(target->mutex);
                    if (target->closed)
                        return false;
                    target->pending.splice(target->pending.end(), entry);
                    return true;
                }
                catch (...)
                {
                    return false;
                }
            }

        private:
            friend class CompletionQueue;

            /**
             * @brief Bind this endpoint to one queue for its entire lifetime.
             * @param target State borrowed only during submission.
             */
            explicit Sender(const std::shared_ptr<State>& target) : state(target) {}

            std::weak_ptr<State> state; ///< Late callbacks cannot keep the host alive.
        };

        /// Start accepting completions immediately.
        CompletionQueue() = default;
        /// Each queue has exactly one consumer.
        CompletionQueue(const CompletionQueue&) = delete;
        /// Prevent replacement while producers hold senders.
        CompletionQueue& operator=(const CompletionQueue&) = delete;
        /// Revoke outstanding senders and discard any undelivered results.
        ~CompletionQueue() { close(); }

        /**
         * @brief Obtain a posting endpoint on the main thread.
         * @return A sender that can be copied into platform callbacks.
         */
        [[nodiscard]] Sender sender() const { return Sender(state); }

        /**
         * @brief Deliver one snapshot in FIFO order on the main thread.
         * Submissions during delivery wait for the next frame. A throwing callback
         * discards the rest of this batch and propagates to the SDL callback guard.
         * @pre Only the host collects, once per frame before BeginFrame.
         */
        void collect()
        {
            if (collecting)
                throw std::logic_error("Cannot collect completions recursively");

            Batch ready;
            {
                std::lock_guard lock(state->mutex);
                ready.swap(state->pending);
            }

            collecting = true;
            try
            {
                for (auto& callback : ready)
                {
                    if (state->closed)
                        break;
                    callback();
                }
            }
            catch (...)
            {
                collecting = false;
                throw;
            }
            collecting = false;
        }

        /**
         * @brief Stop accepting results and discard pending callbacks before app shutdown.
         * @pre Main thread only. An active callback finishes normally.
         */
        void close()
        {
            Batch discarded;
            std::lock_guard lock(state->mutex);
            state->closed = true;
            discarded.swap(state->pending);
        }

    private:
        std::shared_ptr<State> state = std::make_shared<State>(); ///< Stable endpoint for producers.
        bool collecting = false; ///< Main-thread guard against recursive batch delivery.
    };

    /**
     * @brief Host queue collected after sampling time and before scheduled frame work.
     * @ingroup async
     * @code
     * auto sender = Async::completions.sender();
     * // Inside a platform callback holding a copy of sender and an owned result
     * bool accepted = sender.post([result] { processResult(result); });
     * @endcode
     */
    inline CompletionQueue completions;
}
