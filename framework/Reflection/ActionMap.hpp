/**
 * @file
 * @brief Name application callbacks for the same checked connections as reflected methods.
 * @ingroup reflection
 */
#pragma once

#include "Reflection.hpp"
#include <map>

// Application code chooses which commands a particular interface may use.
namespace Reflection
{
    /**
     * @brief A local set of named commands supplied by application subscribers.
     * @ingroup reflection
     * Each callback has an explicit recipient. Existing connections share the callback after
     * the map goes away. Recipient cleanup disconnects them and expires future lookups.
     * @warning Other borrowed captures must outlive every call. Use on the signal thread.
     * @code
     * Reflection::ActionMap actions;
     * actions.add("openScene", *this, &EditorWorkspace::openScene);
     * actions.add("saveScene", *this, [this, &world] { saveScene(world); });
     * Reflection::subscribe(Reflection::view(saveButton), "clicked", actions, "saveScene");
     * @endcode
     */
    class ActionMap
    {
        friend Events::Connection connect(const Value&, std::string_view, const ActionMap&, std::string_view, std::source_location);
        friend bool subscribe(const Value&, std::string_view, const ActionMap&, std::string_view, std::source_location);

    public:
        /**
         * @brief Bind an ordinary void method without registering its class with reflection.
         * @tparam T Subscriber implementing the method.
         * @tparam Args Copyable values or const references, as for Builder::action().
         * @param key Unique, case-sensitive name copied into this map.
         * @param owner Stable recipient responsible for disconnection.
         * @param method Method invoked synchronously on the recipient.
         * @throws std::logic_error For a blank or duplicate name or null method.
         */
        template<class T, class... Args> requires std::derived_from<T, Events::Subscriber>
        void add(std::string_view key, T& owner, void (T::*method)(Args...))
        {
            if (!method)
                throw std::logic_error("Null application method: " + std::string(key));
            add(key, owner, [&owner, method](Args... args) {
                (owner.*method)(std::forward<Args>(args)...);
            });
        }

        /**
         * @brief Bind a copyable callback with a concrete void signature.
         * @tparam F Typed lambda, function pointer or std::function. Give generic lambdas an explicit signature.
         * @param key Unique name within this map, independent of other maps and reflected types.
         * @param owner Cleanup of this subscriber ends the callback's usable lifetime.
         * @param callback Callable shared by all bindings. Captured references remain borrowed.
         * @throws std::logic_error For a blank or duplicate name or empty callback.
         */
        template<class F> requires (!std::is_member_function_pointer_v<F>)
        void add(std::string_view key, Events::Subscriber& owner, F callback)
        {
            store(key, owner, std::function{std::move(callback)});
        }

        /**
         * @brief Invoke a named command directly with the same checks as Value::invoke().
         * @tparam Args Exact unqualified argument types.
         * @param key Case-sensitive command name.
         * @param args Arguments borrowed until the call returns.
         * @return False for unknown commands, expired recipients or incompatible arguments.
         * @note Exceptions from the callback propagate.
         */
        template<class... Args>
        bool invoke(std::string_view key, const Args&... args) const
        {
            const auto* entry = find(key);
            if (!entry)
                return false;
            // Keep the callable alive even if it releases the map during this call.
            auto callback = entry->callback;
            return callback.invoke("run", args...);
        }

    private:
        /**
         * @brief Adapt a callable to one ordinary reflected method per signature.
         * @tparam Args Parameters inferred from the application callback.
         */
        template<class... Args>
        struct Callback
        {
            std::function<void(Args...)> function; ///< Shared by the map and connected listeners.

            /// @param args Checked arguments forwarded by the ordinary action implementation.
            void run(Args... args) { function(std::forward<Args>(args)...); }

            /// @param type Register only the adapter. The application owner stays opaque.
            static void reflect(Builder<Callback>& type) { type.action("run", &Callback::run); }
        };

        /// The map owns callback storage and observes the application recipient separately.
        struct Entry
        {
            Events::Subscriber::Observer recipient; ///< Expires on subscriber cleanup.
            Value callback; ///< Writable view sharing ownership of the typed callback.
        };

        /**
         * @tparam Args Deduced method or callable signature.
         * @param key Owned name after insertion.
         * @param owner Subscriber whose lifetime bounds delivery.
         * @param function Checked before publishing the entry.
         */
        template<class... Args>
        void store(std::string_view key, Events::Subscriber& owner, std::function<void(Args...)> function)
        {
            if (!function || key.find_first_not_of(" \t\r\n\f\v") == std::string_view::npos || entries.contains(key))
                throw std::logic_error("Invalid or duplicate application action: " + std::string(key));
            using Target = Callback<Args...>;
            Value callback(typeOf<Target>(), std::make_shared<Target>(std::move(function)), true);
            entries.emplace(key, Entry{owner.observe(), std::move(callback)});
        }

        /**
         * @param key Name to resolve at invocation or connection time.
         * @return Live entry or nullptr when absent or expired.
         */
        const Entry* find(std::string_view key) const
        {
            const auto it = entries.find(key);
            return it != entries.end() && it->second.recipient.get() ? &it->second : nullptr;
        }

        /**
         * @param source Writable signal owner.
         * @param signal Registered notification name.
         * @param key Command selected by the caller.
         * @param from Original registration site.
         * @return Recipient and listener ready for tracking, or an empty pair on failure.
         */
        std::pair<Events::Subscriber*, Events::Connection> bind(const Value& source, std::string_view signal,
            std::string_view key, std::source_location from) const
        {
            const auto* entry = find(key);
            if (!entry)
                return {};
            return Signal::bind(source, signal, entry->callback, "run", from, entry->recipient.get());
        }

        std::map<std::string, Entry, std::less<>> entries; ///< Names are local to this map.
    };

    /**
     * @brief Keep an individually cancellable connection to an application command.
     * @ingroup reflection
     * @param source Writable signal owner.
     * @param signal Registered signal name.
     * @param actions Map needed only during binding.
     * @param action Application command accepting all emitted arguments or none.
     * @param from Original registration site.
     * @return Keep the handle alive. Invalid bindings return an empty handle.
     */
    [[nodiscard]] inline Events::Connection connect(const Value& source, std::string_view signal,
        const ActionMap& actions, std::string_view action, std::source_location from = std::source_location::current())
    {
        auto [recipient, connection] = actions.bind(source, signal, action, from);
        if (!recipient)
            return {};
        return recipient->track(std::move(connection));
    }

    /**
     * @brief Subscribe an application command for the lifetime of its recipient.
     * @ingroup reflection
     * @param source Writable signal owner.
     * @param signal Registered signal name.
     * @param actions Map needed only during binding.
     * @param action Application command accepting all emitted arguments or none.
     * @param from Original registration site.
     * @return False for missing names, incompatible signatures or an expired recipient.
     */
    inline bool subscribe(const Value& source, std::string_view signal, const ActionMap& actions,
        std::string_view action, std::source_location from = std::source_location::current())
    {
        auto [recipient, connection] = actions.bind(source, signal, action, from);
        if (!recipient)
            return false;
        recipient->retain(std::move(connection));
        return true;
    }

}
