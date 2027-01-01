/**
 * @file
 * @brief Describe typed notifications and connect them to compatible actions.
 * @ingroup reflection
 */
#pragma once

#include "Action.hpp"
#include "../Events/Signal.hpp"
#include <cstddef>
#include <functional>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Signal describes the sender. Both subscription forms share the binding checks in Reflection.hpp.
namespace Reflection
{
    /**
     * @ingroup reflection
     * @brief Connect two live views until either endpoint or the returned handle disconnects.
     * @param source Writable signal owner, borrowed during binding.
     * @param signal Registered signal name.
     * @param target Writable Events::Subscriber at a stable address.
     * @param action Registered method accepting all emitted arguments or none.
     * @param from Original call site for the signal debugger.
     * @return Move-only handle. Invalid names, incompatible signatures or unsuitable owners return an empty handle.
     */
    [[nodiscard]] Events::Connection connect(const Value& source, std::string_view signal,
        const Value& target, std::string_view action, std::source_location from = std::source_location::current());

    /**
     * @ingroup reflection
     * @brief Let the recipient manage a reflected connection just like Signal::subscribe().
     * @param source Writable signal owner.
     * @param signal Case-sensitive registered signal name.
     * @param target Writable Events::Subscriber, borrowed until disconnection.
     * @param action Case-sensitive registered action name.
     * @param from Original call site for the signal debugger.
     * @return True for each new listener. False for invalid endpoints, names or signatures.
     * @note Delivery is synchronous. Canvas cleanup disconnects retiring recipients before sweeping them.
     * @code
     * Reflection::subscribe(Reflection::view(button), "clicked", Reflection::view(window), "hide");
     * @endcode
     */
    bool subscribe(const Value& source, std::string_view signal, const Value& target,
        std::string_view action, std::source_location from = std::source_location::current());

    /**
     * @brief Description of a live event source. Reflection permits listening but never emitting.
     * @ingroup reflection
     */
    class Signal
    {
        friend class ActionMap;
        template<class> friend class Builder;
        friend Events::Connection connect(const Value&, std::string_view, const Value&, std::string_view, std::source_location);
        friend bool subscribe(const Value&, std::string_view, const Value&, std::string_view, std::source_location);

    public:
        /// @return Case-sensitive registration name.
        std::string_view name() const { return key; }
        /// @return Number of values delivered together.
        std::size_t argumentCount() const { return parameters.size(); }

        /**
         * @param index Zero-based position in the signal signature.
         * @return Declared type without reference or const qualifiers.
         * @throws std::out_of_range For an invalid index.
         */
        const Type& argumentType(std::size_t index) const { return parameters.at(index)(); }

        /**
         * @param action Candidate receiver, independent of any particular instance.
         * @return True for zero parameters or an exact ordered match. No conversions or partial forwarding.
         */
        bool compatible(const Action& action) const
        {
            if (!action.argumentCount())
                return true;
            if (action.argumentCount() != argumentCount())
                return false;
            for (std::size_t i = 0; i < argumentCount(); ++i)
                if (&action.argumentType(i) != &argumentType(i))
                    return false;
            return true;
        }

    private:
        /**
         * @brief Resolve both names once. The caller must immediately give the recipient cancellation rights.
         * @param source Borrowed signal owner.
         * @param signal Registered signal key.
         * @param target Stable reflected instance or an owned callback from ActionMap.
         * @param action Registered method key.
         * @param from Registration site.
         * @param recipient For application callbacks, the subscriber responsible for the callback.
         * @return Recipient and its new listener, or an empty pair for a mismatch.
         */
        static std::pair<Events::Subscriber*, Events::Connection> bind(const Value& source, std::string_view signal,
            const Value& target, std::string_view action, std::source_location from,
            Events::Subscriber* recipient = nullptr);

        std::string key; ///< Owned public name.
        std::vector<const Type& (*)()> parameters; ///< Lazy because signals frequently send their own owner.
        /// Recover the typed event member and connect to a process-lifetime action descriptor.
        std::function<Events::Connection(const Value&, const Value&, const Action&, std::source_location)> listen;
    };

    inline Events::Connection connect(const Value& source, std::string_view signal,
        const Value& target, std::string_view action, std::source_location from)
    {
        auto [recipient, connection] = Signal::bind(source, signal, target, action, from);
        if (!recipient)
            return {};
        return recipient->track(std::move(connection));
    }

    inline bool subscribe(const Value& source, std::string_view signal,
        const Value& target, std::string_view action, std::source_location from)
    {
        auto [recipient, connection] = Signal::bind(source, signal, target, action, from);
        if (!recipient)
            return false;
        recipient->retain(std::move(connection));
        return true;
    }
}
