/**
 * @file
 * @brief Describe checked reads, writes and transfers of a reflected property.
 * @ingroup reflection
 */
#pragma once

#include "Value.hpp"
#include <functional>
#include <memory>
#include <string>
#include <string_view>

// Properties keep type information and access functions together for reuse across object instances.
namespace Reflection
{
    /**
     * @brief Reusable description of one named property. Access functions check the supplied owner.
     * @ingroup reflection
     */
    class Property
    {
        template<class> friend class Builder;
        friend class Type;

    public:
        /// @return Stable key within this type and its descendants.
        std::string_view name() const { return key; }
        /// @return Optional display and editing rules with the same lifetime as this descriptor.
        const PropertyMetadata& metadata() const { return information; }
        /// @return Declared value type, discovered lazily to avoid recursive registration.
        const Type& type() const { return describeValue(); }
        /// @return True when the property can be set on a mutable owner.
        bool writable() const { return bool(write); }
        /// @return True for stored fields, false for getter snapshots.
        bool isMember() const { return stored; }
        /// @return Whether registration supplied a typed property identity.
        bool hasDefinition() const { return bool(definitionID); }

        /**
         * @param other Descriptor on a potentially different owner.
         * @return True only for the same shared definition and exact value type.
         */
        bool sharesDefinition(const Property& other) const
        {
            return definitionID && definitionID == other.definitionID && &type() == &other.type();
        }

        /**
         * @brief Transfer a shared property using its registered reader and checked write path.
         * @param owner Destination owner, including any access restrictions inherited from its parents.
         * @param source Descriptor sharing this property's typed identity.
         * @param sourceOwner Object supplying the value. Getter snapshots survive through the write.
         * @return False on an identity, owner, access or validation failure.
         */
        bool copyFrom(const Value& owner, const Property& source, const Value& sourceOwner) const
        {
            return writable() && owner.writable() && sharesDefinition(source) &&
                   transfer(*this, owner, source.read(sourceOwner));
        }

        /**
         * @param owner Live owner or compatible descendant.
         * @return Member view or getter snapshot. Empty for incompatible owners.
         */
        Value read(const Value& owner) const { return fetch(owner); }

        /**
         * @tparam T Exact property type.
         * @param owner Writable owner or compatible descendant.
         * @param input Replacement value, consumed synchronously.
         * @return False for access or type failures and values outside this property's limits.
         * @note Validation applies to this individual write. Direct C++ edits, raw edit() pointers
         * and whole-structure assignments do not run nested checks. Keep invariants in the model.
         */
        template<class T> bool set(const Value& owner, const T& input) const
        {
            return write && owner.writable() && &type() == &typeOf<T>() &&
                   information.numeric.limits.accepts(input) && write(owner, std::addressof(input));
        }

    private:
        /// Only the typed builder may pair an access function with a value type.
        Property() = default;

        bool stored = false; ///< Member traversal can skip computed snapshots without invoking them.

        std::string key; ///< Owned property name.
        std::shared_ptr<const void> definitionID; ///< Shared identity, empty for string-only registrations.
        /// Recover the registered C++ type at the boundary between two runtime descriptors.
        bool (*transfer)(const Property&, const Value&, const Value&) = nullptr;
        PropertyMetadata information; ///< Validated once when the descriptor is built.
        const Type& (*describeValue)() = nullptr; ///< Typed lookup for the property's declared type.
        std::function<Value(const Value&)> fetch; ///< Member or getter reader.
        std::function<bool(const Value&, const void*)> write; ///< Checked setter, empty for observations.
    };
}
