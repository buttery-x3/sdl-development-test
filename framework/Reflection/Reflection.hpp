/**
 * @file
 * @defgroup reflection Reflection
 * @brief Describe ordinary C++ members and access them through checked runtime views.
 */
#pragma once

#include "PropertyDefinition.hpp"
#include <concepts>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <typeindex>
#include <type_traits>
#include <utility>
#include <vector>

/**
 * @brief Opt-in descriptions, shared for the lifetime of the program.
 * @ingroup reflection
 * @code
 * if (auto* selected = selection.get())
 * {
 *     auto object = Reflection::view(*selected);
 *     auto transform = object.read("transform");
 *     auto angle = transform.read("rotation");
 *     if (auto* degrees = angle.get<double>())
 *         transform.set("rotation", *degrees + 45.0);
 *     object.set("zIndex", 30);
 * }
 * @endcode
 */
namespace Reflection
{
    class Type;
    class Value;
    template<class T> class Builder;

    /** @addtogroup reflection
     *  @{
     */

    /**
     * @brief Build once on first use. Descriptions never hold an inspected instance.
     * @tparam T Unqualified C++ type. Unregistered types are opaque leaves.
     * @return Immutable process-local description, including inherited properties.
     */
    template<class T> const Type& typeOf();

    /**
     * @brief Borrow a live object, preserving constness and discovering opted-in runtime types.
     * A polymorphic object can supply its concrete description through reflectedType().
     * Worlds bind it automatically during creation. Wait for creation to finish before inspection.
     * If no exact runtime description is available, the static type is used.
     * @tparam T Mutable or const object type, deduced from an lvalue.
     * @param object Existing instance. Resolve handles again before each independent operation.
     * @return View valid only while the object and its storage remain live.
     */
    template<class T> Value view(T& object);

    /** @} */

    /**
     * @ingroup reflection
     * @brief A live reference or a read-only snapshot returned by a getter.
     * @warning A borrowed view does not extend an object's lifetime. Keep ObjectHandle across
     * frames and reacquire the view after lookup. Nested views of snapshots share their storage.
     */
    class Value
    {
        template<class> friend class Builder;
        template<class T> friend Value view(T&);

    public:
        /// Create an empty result for missing properties or incompatible owners.
        Value() = default;

        /// @return True when this result points to a value, including false or zero.
        explicit operator bool() const { return data.get() != nullptr; }

        /// @return Description of this value, or nullptr for a failed read.
        const Type* type() const { return data ? description : nullptr; }

        /// @return Whether this reference permits writes, subject to each property's access rules.
        bool writable() const { return data && mutableAccess; }

        /**
         * @tparam T Unqualified value type or registered base.
         * @return Borrowed pointer, or nullptr on mismatch. Keep the view alive for snapshot data.
         */
        template<class T> const T* get() const &
        {
            return static_cast<const T*>(address(typeOf<T>()));
        }

        /// @tparam T Keep the Value in a local variable before borrowing a T pointer.
        template<class T> const T* get() const && = delete;

        /**
         * @tparam T Unqualified value type or registered base.
         * @return Mutable borrowed pointer only for writable storage of a compatible type.
         */
        template<class T> T* edit() const &
        {
            return writable() ? const_cast<T*>(get<T>()) : nullptr;
        }

        /// @tparam T Keep the Value in a local variable before editing a T through a pointer.
        template<class T> T* edit() const && = delete;

        /**
         * @param key Registered property name.
         * @return Borrowed member, owned getter result, or an empty view on a miss.
         */
        Value read(std::string_view key) const;

        /**
         * @tparam T Exact property type. No parsing or numeric conversions occur.
         * @param key Registered property name.
         * @param input Replacement copied or passed to the setter during this call.
         * @return False for missing, read-only, incompatible or out-of-limits writes.
         */
        template<class T> bool set(std::string_view key, const T& input) const;

        /**
         * @brief Copy the current value of a shared property, including getter results.
         * @tparam T Copyable property type. Pointers and views still borrow their underlying data.
         * @param definition Same definition used at registration.
         * @return A snapshot, or std::nullopt for an empty view or unmatched definition.
         */
        template<class T> std::optional<T> read(const PropertyDefinition<T>& definition) const;

        /**
         * @brief Write through the owner's registered member or setter.
         * @tparam T Exact value type deduced from both arguments.
         * @param definition Same definition used at registration.
         * @param input New value, checked against the property's hard limits.
         * @return False for missing, mismatched, read-only or rejected writes.
         */
        template<class T> bool set(const PropertyDefinition<T>& definition, const T& input) const;

    private:
        /**
         * @param type Concrete description matching the stored address.
         * @param storage Aliasing pointer, empty ownership for live objects.
         * @param allowWrites True only for mutable lvalues reached through writable parents.
         */
        Value(const Type& type, std::shared_ptr<const void> storage, bool allowWrites)
            : description(&type), data(std::move(storage)), mutableAccess(allowWrites) {}

        /**
         * @param target Requested owner or value type.
         * @return Pointer adjusted at each registered base boundary, or nullptr on mismatch.
         */
        const void* address(const Type& target) const;

        const Type* description = nullptr; ///< Static metadata for the stored address.
        std::shared_ptr<const void> data; ///< Empty owner for borrows, shared owner for getter results.
        bool mutableAccess = false; ///< Read-only ancestors and getter snapshots prohibit edits.
    };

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

    /**
     * @brief Immutable type metadata. The property list is flattened base first, in declaration order.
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
    };

    inline const void* Value::address(const Type& target) const
    {
        auto* pointer = data.get();
        for (auto* current = type(); current; current = current->parent)
        {
            if (current == &target)
                return pointer;
            if (current->parent)
                pointer = current->upcast(pointer);
        }
        return nullptr;
    }

    inline Value Value::read(std::string_view key) const
    {
        const auto* field = type() ? type()->find(key) : nullptr;
        return field ? field->read(*this) : Value{};
    }

    template<class T>
    bool Value::set(std::string_view key, const T& input) const
    {
        const auto* field = type() ? type()->find(key) : nullptr;
        return field && field->set(*this, input);
    }

    template<class T>
    std::optional<T> Value::read(const PropertyDefinition<T>& definition) const
    {
        const auto* field = type() ? type()->find(definition) : nullptr;
        if (!field)
            return std::nullopt;
        const auto snapshot = field->read(*this);
        if (const auto* value = snapshot.template get<T>())
            return *value;
        return std::nullopt;
    }

    template<class T>
    bool Value::set(const PropertyDefinition<T>& definition, const T& input) const
    {
        const auto* field = type() ? type()->find(definition) : nullptr;
        return field && field->set(*this, input);
    }

    /**
     * @ingroup reflection
     * @brief Register members once beside their declarations. Register a base before local fields.
     * @tparam T Class or struct being described.
     * @code
     * static void reflect(Reflection::Builder<Visual2D>& type)
     * {
     *     type.name("Visual2D");
     *     type.base<Object2D>();
     *     type.property(visibleProperty, &Visual2D::visible);
     *     type.property(zIndexProperty, &Visual2D::zIndex, &Visual2D::setZIndex);
     * }
     * @endcode
     */
    template<class T>
    class Builder
    {
        template<class U> friend const Type& typeOf();

    public:
        /// Registration is confined to the creation of the cached description.
        Builder(const Builder&) = delete;
        /// A builder cannot be redirected to another description.
        Builder& operator=(const Builder&) = delete;

        /**
         * @param label Public type name copied into the cached description.
         * @throws std::logic_error If the supplied name is empty or entirely whitespace.
         */
        void name(std::string_view label)
        {
            if (label.find_first_not_of(" \t\r\n\f\v") == std::string_view::npos)
                throw std::logic_error(std::string("Empty reflected type name for ") + description.native().name());
            description.label = label;
        }

        /**
         * @brief Include inherited properties and register the correct pointer adjustment.
         * @tparam Base Accessible, unambiguous reflected base class.
         * @throws std::logic_error If called twice or after registering local properties.
         */
        template<class Base> requires std::derived_from<T, Base> && (!std::same_as<T, Base>)
        void base()
        {
            if (description.parent || !description.fields.empty())
                throw std::logic_error("Register one reflected base before local properties");
            description.parent = &typeOf<Base>();
            description.upcast = [](const void* object) -> const void* {
                return static_cast<const Base*>(static_cast<const T*>(object));
            };
            description.fields = description.parent->properties();
        }

        /**
         * @brief Bind a shared definition to an ordinary member.
         * @tparam V Exact shared value type.
         * @param definition Key and metadata shared across owners.
         * @param member Member on this owner.
         */
        template<class V>
        void property(const PropertyDefinition<V>& definition, V T::* member)
        {
            property(definition.name, member, definition.metadata);
            share(definition);
        }

        /**
         * @brief Expose a shared member and its descendants without write access.
         * @tparam V Exact shared value type.
         * @param definition Key and metadata shared across owners.
         * @param member Member to observe.
         */
        template<class V>
        void readOnly(const PropertyDefinition<V>& definition, V T::* member)
        {
            readOnly(definition.name, member, definition.metadata);
            share(definition);
        }

        /**
         * @brief Bind a shared definition to a getter and optional setter.
         * @tparam V Exact shared value type.
         * @param definition Key and metadata shared across owners.
         * @param getter Read a snapshot from this owner.
         * @param setter Apply a replacement, or omit for read-only access.
         */
        template<class V> requires (!std::is_reference_v<V>)
        void property(const PropertyDefinition<V>& definition, V (T::*getter)() const,
                      std::type_identity_t<void (T::*)(V)> setter = nullptr)
        {
            property(definition.name, getter, setter, definition.metadata);
            share(definition);
        }

        /**
         * @brief Expose an assignable data member by reference, preserving owner constness.
         * @tparam V Member type.
         * @param key Unique property name.
         * @param member Pointer to the member, independent of any instance.
         * @param metadata Optional property details validated and stored on the descriptor.
         */
        template<class V>
        void property(std::string_view key, V T::* member, PropertyMetadata metadata = {})
        {
            auto& field = bind(key, member, true, std::move(metadata));
            if constexpr (std::is_copy_assignable_v<V>)
                field.write = [member](const Value& owner, const void* input) {
                    auto* object = owner.edit<T>();
                    if (!object)
                        return false;
                    object->*member = *static_cast<const V*>(input);
                    return true;
                };
        }

        /**
         * @brief Borrow a member without granting writes to it or its nested properties.
         * @tparam V Member type.
         * @param key Unique property name.
         * @param member Pointer to the observed member.
         * @param metadata Optional property details validated and stored on the descriptor.
         */
        template<class V>
        void readOnly(std::string_view key, V T::* member, PropertyMetadata metadata = {})
        {
            bind(key, member, false, std::move(metadata));
        }

        /**
         * @brief Read an owned snapshot and route all edits through a setter on the live owner.
         * @tparam V Value returned by the getter and accepted by the setter.
         * @param key Unique property name.
         * @param getter Const member function returning a value.
         * @param setter Optional member function. Pass nullptr before metadata for a read-only getter.
         * @param metadata Optional property details validated and stored on the descriptor.
         */
        template<class V> requires (!std::is_reference_v<V>)
        void property(std::string_view key, V (T::*getter)() const, std::type_identity_t<void (T::*)(V)> setter = nullptr,
                      PropertyMetadata metadata = {})
        {
            auto& field = add<V>(key, std::move(metadata));
            field.fetch = [getter](const Value& owner) -> Value {
                const auto* object = owner.get<T>();
                if (!object)
                    return {};
                return Value(typeOf<V>(), std::make_shared<V>((object->*getter)()), false);
            };
            if (setter)
                field.write = [setter](const Value& owner, const void* input) {
                    auto* object = owner.edit<T>();
                    if (!object)
                        return false;
                    (object->*setter)(*static_cast<const V*>(input));
                    return true;
                };
        }

    private:
        /**
         * @param target Description under construction. Never retain the builder.
         */
        explicit Builder(Type& target) : description(target) {}

        /**
         * @brief Retain typed assignment for a shared member or accessor after type erasure.
         * @tparam V Exact property value type.
         * @param definition Identity of the descriptor just added.
         */
        template<class V>
        void share(const PropertyDefinition<V>& definition)
        {
            auto& field = description.fields.back();
            field.definitionID = definition.identity;
            field.transfer = [](const Property& destination, const Value& owner, const Value& input) {
                const auto* value = input.get<V>();
                return value && destination.set(owner, *value);
            };
        }

        /**
         * @tparam V Declared property type.
         * @param key Unique nonempty key.
         * @param metadata Optional property details validated and stored on the descriptor.
         * @return New descriptor valid until the next registration.
         * @throws std::logic_error For invalid metadata or empty or duplicate keys, including inherited names.
         */
        template<class V>
        Property& add(std::string_view key, PropertyMetadata metadata)
        {
            if (key.empty() || description.find(key))
                throw std::logic_error("Empty or duplicate reflected property: " + std::string(key));
            Property field;
            field.key = key;
            metadata.validate<V>(field.key);
            field.information = std::move(metadata);
            field.describeValue = &typeOf<std::remove_cv_t<V>>;
            description.fields.push_back(std::move(field));
            return description.fields.back();
        }

        /**
         * @tparam V Declared member type.
         * @param key Unique property name.
         * @param member Member address relative to its declaring class.
         * @param allowWrites False restricts the entire member subtree to reads.
         * @param metadata Optional property details validated and stored on the descriptor.
         * @return Descriptor with a reader that shares any parent snapshot lifetime.
         */
        template<class V>
        Property& bind(std::string_view key, V T::* member, bool allowWrites, PropertyMetadata metadata)
        {
            auto& field = add<V>(key, std::move(metadata));
            field.stored = true;
            field.fetch = [member, allowWrites](const Value& owner) -> Value {
                const auto* object = owner.get<T>();
                if (!object)
                    return {};
                const auto* address = std::addressof(object->*member);
                return Value(typeOf<std::remove_cv_t<V>>(), {owner.data, address},
                             allowWrites && owner.writable() && !std::is_const_v<V>);
            };
            return field;
        }

        Type& description; ///< Only mutable during one-time registration.
    };

    /** @addtogroup reflection
     *  @{
     */

    /**
     * @brief Use the class's static reflect() or specialise this function for external structures.
     * @tparam T Class being described.
     * @param type Temporary builder. Never read live instances during registration.
     */
    template<class T>
    void describe(Builder<T>& type)
    {
        if constexpr (requires { T::reflect(type); })
            T::reflect(type);
    }

    template<class T>
    const Type& typeOf()
    {
        static_assert(std::same_as<T, std::remove_cvref_t<T>>, "Use the unqualified value type");
        static const Type description = [] {
            Type result(typeid(T));
            if constexpr (std::is_class_v<T>)
            {
                Builder<T> builder(result);
                describe(builder);
            }
            return result;
        }();
        return description;
    }

    template<class T>
    Value view(T& object)
    {
        using U = std::remove_const_t<T>;
        const Type* type = &typeOf<U>();
        const void* address = std::addressof(object);
        if constexpr (std::is_polymorphic_v<U> &&
                      requires { { object.reflectedType() } -> std::same_as<const Type&>; })
        {
            const auto& actual = object.reflectedType();
            // Only pair the complete object's address with a matching runtime description.
            if (actual.native() == typeid(object))
            {
                type = &actual;
                address = dynamic_cast<const void*>(std::addressof(object));
            }
        }
        return Value(*type, {std::shared_ptr<const void>{}, address}, !std::is_const_v<T>);
    }

    /** @} */
}
