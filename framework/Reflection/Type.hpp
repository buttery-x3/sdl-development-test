/**
 * @file
 * @brief Immutable descriptions of registered types and their inherited members.
 * @ingroup reflection
 */
#pragma once

#include "Property.hpp"
#include "Signal.hpp"
#include <string>
#include <string_view>
#include <typeindex>
#include <typeinfo>
#include <vector>

// Type collects the ordered descriptors used for lookup, invocation and base adjustment.
namespace Reflection
{
    /**
     * @brief Immutable type metadata. Members are flattened base first, in declaration order.
     * @ingroup reflection
     */
    class Type
    {
        friend class Value;
        template<class> friend class Builder;
        template<class T> friend const Type& typeOf();

    public:
        /// @return Explicit type name, or a compiler-specific diagnostic name for opaque values.
        std::string_view name() const { return hasExplicitName() ? std::string_view(label) : identity.name(); }
        /// @return Whether registration supplied a public name instead of relying on the diagnostic fallback.
        bool hasExplicitName() const { return !label.empty(); }
        /// @return Direct reflected base, or nullptr for a root.
        const Type* base() const { return parent; }
        /// @return Reusable ordered descriptions, including inherited members.
        const std::vector<Property>& properties() const { return fields; }

        /// @return Callable methods in registration order, separate from serializable properties.
        const std::vector<Action>& actions() const { return methods; }

        /// @return Registered signals in base-first order, independent of properties and actions.
        const std::vector<Signal>& signals() const { return notifications; }

        /**
         * @param key Case-sensitive signal name.
         * @return Stable description or nullptr for an unknown signal.
         */
        const Signal* findSignal(std::string_view key) const
        {
            for (const auto& signal : notifications)
                if (signal.name() == key)
                    return &signal;
            return nullptr;
        }

        /**
         * @param key Case-sensitive action name.
         * @return Stable descriptor including inherited actions, or nullptr on a miss.
         */
        const Action* findAction(std::string_view key) const
        {
            for (const auto& method : methods)
                if (method.name() == key)
                    return &method;
            return nullptr;
        }

        /**
         * @param key Case-sensitive property name.
         * @return Stable property descriptor or nullptr when absent.
         */
        const Property* find(std::string_view key) const
        {
            for (const auto& field : fields)
                if (field.name() == key)
                    return &field;
            return nullptr;
        }

        /**
         * @tparam T Shared property type.
         * @param definition Typed identity to match, including inherited registrations.
         * @return Registered descriptor or nullptr. A matching name alone is insufficient.
         */
        template<class T> const Property* find(const PropertyDefinition<T>& definition) const
        {
            const auto* field = find(definition.name);
            return field && field->definitionID && field->definitionID == definition.identity ? field : nullptr;
        }

        /// @return C++ runtime identity for dispatch within this program, never a persistent ID.
        std::type_index native() const { return identity; }

    private:
        /**
         * @param info C++ identity of the described type.
         */
        explicit Type(const std::type_info& info) : identity(info) {}

        std::string label; ///< Explicit public name, empty for types using the native diagnostic name.
        std::type_index identity; ///< Exact C++ type for runtime discovery.
        const Type* parent = nullptr; ///< Single explicitly registered public base.
        const void* (*upcast)(const void*) = nullptr; ///< C++ base adjustment, including nonzero offsets.
        std::vector<Property> fields; ///< Populated once during typeOf().
        std::vector<Action> methods; ///< Explicitly exposed methods, including inherited actions.
        std::vector<Signal> notifications; ///< Registered events in declaration order.
        Events::Subscriber* (*subscriber)(const Value&) = nullptr; ///< Recover a public Subscriber without reflecting it.
        friend class Signal;
    };
}
