/**
 * @file
 * @brief Ordered, synchronous notifications for application and framework code.
 * @ingroup events
 */
#pragma once

#include "Subscriber.hpp"
#include <concepts>
#include <functional>
#include <map>
#include <source_location>

// Use subscribe() for owner-managed listeners and connect() for individually controlled lifetimes.
namespace Events
{
    /**
     * @brief Notify registered listeners immediately in registration order.
     * @ingroup events
     * @tparam Args Listener parameters. Use references to share an event across listeners.
     *
     * Use a signal to let other objects react to an action. Override a virtual
     * function when implementing the object's own behaviour. Use one thread only.
     * @code
     * Events::Signal<int> healthChanged;
     * healthChanged.subscribe(*this, &Player::showHealth);
     * healthChanged.emit(75);
     * @endcode
     */
    template<typename... Args>
    class Signal
    {
        struct Registry;

    public:
        /**
         * @brief Copyable permission to emit while the original signal exists.
         * @ingroup events
         * Copies can travel through a platform callback. Only emit on the
         * application thread, where connections and signal lifetime are managed.
         */
        class Emitter
        {
        public:
            /**
             * @brief Notify current listeners synchronously, doing nothing if the signal expired.
             * @param args Values or references valid throughout this call.
             */
            void emit(Args... args) const
            {
                Signal::dispatch(source, [] { return true; }, args...);
            }

        private:
            friend class Signal;

            /**
             * @brief Observe one signal without extending its lifetime.
             * @param registry Listener storage owned by the signal.
             */
            explicit Emitter(const std::shared_ptr<Registry>& registry) : source(registry) {}

            std::weak_ptr<Registry> source; ///< Expires with the originating signal.
        };

        /// Allocate listener storage on the first connection or emitter request.
        Signal() = default;
        /// Prevent a second signal from sharing this listener list.
        Signal(const Signal&) = delete;
        /// Keep existing connections tied to the original signal.
        Signal& operator=(const Signal&) = delete;

        /**
         * @brief Retain the ability to emit later without capturing the signal owner.
         * @return A weak endpoint, valid even when acquired before the first subscription.
         * Listeners are selected at emission time. Own any deferred arguments separately.
         * @code
         * auto notify = completed.emitter();
         * bool accepted = Async::completions.sender().post([notify, result] {
         *     notify.emit(result);
         * });
         * @endcode
         */
        [[nodiscard]] Emitter emitter()
        {
            ensureRegistry();
            return Emitter(registry);
        }

        /**
         * @brief Register a lambda or free function. Keep the returned connection.
         * @param callback Copyable callable. Borrowed captures must outlive their use.
         * @param from Registration site recorded automatically for the debugger.
         * @return A move-only connection, disconnected for an empty callback.
         */
        [[nodiscard]] Connection connect(std::function<void(Args...)> callback,
                                         std::source_location from = std::source_location::current())
        {
            if (!callback)
                return {};
            ensureRegistry();

            const auto id = registry->nextID++;
            registry->listeners.emplace(id, std::make_shared<Listener>(
                Listener{std::move(callback), from}));
            return Connection(registry, id);
        }

        /**
         * @brief Register a member function. Store the connection on the listener.
         * @tparam T Class implementing the callback.
         * @param owner Borrowed target. Keep its address stable until disconnected.
         * @param method Member function matching the signal parameters.
         * @param from Registration site recorded automatically for the debugger.
         * @return A move-only connection, disconnected for a null owner or method.
         */
        template<typename T>
        [[nodiscard]] Connection connect(T* owner, void (T::*method)(Args...),
                                         std::source_location from = std::source_location::current())
        {
            if (!owner || !method)
                return {};
            return connect([owner, method](Args... args) {
                (owner->*method)(std::forward<Args>(args)...);
            }, from);
        }

        /**
         * @brief Register a callback until the subscriber disconnects or either side is destroyed.
         * @param owner Stable listener responsible for retaining this subscription.
         * @param callback Copyable callable. Other borrowed captures must outlive their use.
         * @param from Original registration site for the debugger.
         * @note Each call adds a listener. Use connect() to replace or disconnect one independently.
         */
        void subscribe(Subscriber& owner, std::function<void(Args...)> callback,
                       std::source_location from = std::source_location::current())
        {
            owner.retain(connect(std::move(callback), from));
        }

        /**
         * @brief Register a member function with its target as subscription owner.
         * @tparam T Subscriber implementing the callback.
         * @param owner Stable listener that receives the calls and owns the connection.
         * @param method Member function matching the signal parameters. Null is ignored.
         * @param from Original registration site for the debugger.
         */
        template<typename T> requires std::derived_from<T, Subscriber>
        void subscribe(T& owner, void (T::*method)(Args...),
                       std::source_location from = std::source_location::current())
        {
            static_cast<Subscriber&>(owner).retain(connect(&owner, method, from));
        }

        /**
         * @brief Call listeners synchronously, skipping any disconnected before their turn.
         * @param args Values copied to each listener or references shared by all.
         *
         * New registrations wait for the next emit(), including a nested emit().
         * Destroying the signal stops remaining calls. The active callback can finish.
         */
        void emit(Args... args) const
        {
            emitWhile([] { return true; }, std::forward<Args>(args)...);
        }

        /**
         * @brief Emit in registration order until a condition becomes false.
         * Uses the same registration boundary as emit(). Each callback stays alive
         * for its own call, even if it disconnects itself or destroys the signal.
         * @tparam Predicate Callable returning a boolean with no arguments.
         * @param keepGoing Read-only check performed before each listener.
         * @param args Same values or shared references as emit().
         */
        template<typename Predicate>
        void emitWhile(Predicate keepGoing, Args... args) const
        {
            if (registry)
                dispatch(registry, keepGoing, args...);
        }

    private:
        /// One registration, retained independently while its callback executes.
        struct Listener
        {
            /// Stored callable. Member registrations borrow their target.
            std::function<void(Args...)> callback;
            std::source_location registeredFrom; ///< Inspect at dispatch to find the connect() call.
        };

        /// Ordered storage for one signal signature and instance.
        struct Registry : Internal::Registry
        {
            /// Next key and exclusive upper limit for a new emission.
            std::uint64_t nextID = 1;
            /// Live listeners ordered by registration, including any added during dispatch.
            std::map<std::uint64_t, std::shared_ptr<Listener>> listeners;

            /**
             * @param id Listener ID observed by one or more cancellation handles.
             * @return Whether this listener can still receive calls.
             */
            bool contains(std::uint64_t id) const override { return listeners.contains(id); }

            /**
             * @brief Disconnect a listener without interrupting a call already in progress.
             * @param id Key held by the disconnecting handle.
             */
            void remove(std::uint64_t id) override { listeners.erase(id); }
        };

        /// Give connections and emitters the same stable registry regardless of creation order.
        void ensureRegistry()
        {
            if (!registry)
                registry = std::make_shared<Registry>();
        }

        /**
         * @brief Share ordered delivery between direct calls and retained emitters.
         * @tparam Predicate Read-only condition checked before each call.
         * @param source Copied weak reference so callbacks may destroy either caller.
         * @param keepGoing Whether delivery should continue.
         * @param args Arguments borrowed from the active emission.
         */
        template<typename Predicate>
        static void dispatch(std::weak_ptr<Registry> source, Predicate&& keepGoing, Args&... args)
        {
            auto live = source.lock();
            if (!live)
                return;

            const auto limit = live->nextID;
            std::uint64_t last = 0;
            for (; live; live = source.lock())
            {
                // Look up the next live ID afresh. Callbacks can erase any registration.
                auto it = live->listeners.upper_bound(last);
                if (it == live->listeners.end() || it->first >= limit || !keepGoing())
                    break;
                last = it->first;
                auto listener = it->second;
                // Keep only this listener alive if it disconnects itself mid-call.
                live.reset();
                listener->callback(args...);
            }
        }

        /// Sole persistent owner of the listener registry. Connections and emitters observe it.
        std::shared_ptr<Registry> registry;
    };
}
