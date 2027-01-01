/**
 * @file
 * @brief Register strongly typed members on a reflected type.
 * @ingroup reflection
 */
#pragma once

#include "Type.hpp"
#include <array>
#include <concepts>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

// Builder records a type's base and adapts C++ members to reusable descriptors.
namespace Reflection
{
    /**
     * @ingroup reflection
     * @brief Register members once beside their declarations. Register a base before local members.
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
         * @brief Include inherited properties, actions and signals with the correct pointer adjustment.
         * @tparam Base Accessible, unambiguous reflected base class.
         * @throws std::logic_error If called twice or after registering local members.
         */
        template<class Base> requires std::derived_from<T, Base> && (!std::same_as<T, Base>)
        void base()
        {
            if (description.parent || !description.fields.empty() || !description.methods.empty() ||
                !description.notifications.empty())
                throw std::logic_error("Register one reflected base before local members");
            description.parent = &typeOf<Base>();
            description.upcast = [](const void* object) -> const void* {
                return static_cast<const Base*>(static_cast<const T*>(object));
            };
            description.fields = description.parent->properties();
            description.methods = description.parent->actions();
            description.notifications = description.parent->signals();
        }

        /**
         * @brief Expose a signal member for checked subscription. No live instances are retained here.
         * @tparam Args Declared event arguments, borrowed read-only for the duration of delivery.
         * @param key Unique signal name independent of actions and properties.
         * @param member Signal member pointer, for example &Button::clicked.
         * @throws std::logic_error For a blank name, inherited or local duplicate, or null member.
         */
        template<class... Args>
        void signal(std::string_view key, Events::Signal<Args...> T::*member)
        {
            if (!member || key.find_first_not_of(" \t\r\n\f\v") == std::string_view::npos ||
                description.findSignal(key))
                throw std::logic_error("Invalid or duplicate reflected signal: " + std::string(key));

            Signal signal;
            signal.key = key;
            signal.parameters = {&typeOf<std::remove_cvref_t<Args>>...};
            signal.listen = [member](const Value& source, const Value& target, const Action& action,
                                     std::source_location from) {
                auto* sender = source.edit<T>();
                return (sender->*member).connect([target, &action](Args... args) {
                    if (!action.argumentCount())
                    {
                        action.invoke(target);
                        return;
                    }
                    // Preserve the declared signature even when a base reference carries a derived object.
                    const std::array<Value, sizeof...(Args)> values{
                        Value(typeOf<std::remove_cvref_t<Args>>(),
                              {std::shared_ptr<const void>{}, std::addressof(args)}, false)...};
                    action.invoke(target, values);
                }, from);
            };
            description.notifications.push_back(std::move(signal));
        }

        /**
         * @brief Expose an ordinary non-const void method for synchronous invocation.
         * @tparam Args Copyable values or const lvalue references borrowed only during invocation.
         * @param key Unique action name, independent of property names.
         * @param method Member pointer inferred from the declaration.
         * @throws std::logic_error For a blank name, duplicate action (including inherited) or null method.
         * @code
         * type.action("setEnabled", &Button::setEnabled);
         * @endcode
         */
        template<class... Args>
        void action(std::string_view key, void (T::*method)(Args...))
        {
            static_assert(((std::same_as<Args, const std::remove_cvref_t<Args>&> ||
                            (!std::is_reference_v<Args> && std::copy_constructible<Args>)) && ...),
                          "Actions accept values or const lvalue references");
            if (!method || key.find_first_not_of(" \t\r\n\f\v") == std::string_view::npos ||
                description.findAction(key))
                throw std::logic_error("Invalid or duplicate reflected action: " + std::string(key));

            Action action;
            action.key = key;
            action.parameters = {&typeOf<std::remove_cvref_t<Args>>...};
            action.call = [method](const Value& owner, std::span<const Value> arguments) {
                auto* target = owner.edit<T>();
                if (!target)
                    return false;
                // Pair each checked argument with its original C++ parameter type.
                [&]<std::size_t... I>(std::index_sequence<I...>) {
                    (target->*method)(*arguments[I].get<std::remove_cvref_t<Args>>()...);
                }(std::index_sequence_for<Args...>{});
                return true;
            };
            description.methods.push_back(std::move(action));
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
}
