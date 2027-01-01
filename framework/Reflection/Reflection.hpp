/**
 * @file
 * @defgroup reflection Reflection
 * @brief Describe ordinary C++ members and access them through checked runtime views.
 */
#pragma once

// Public entry point. Keep ActionMap and PropertyBinding optional for callers that need them.
#include "Forward.hpp"
#include "Value.hpp"
#include "Property.hpp"
#include "Action.hpp"
#include "Signal.hpp"
#include "Type.hpp"
#include "Builder.hpp"
#include "Value.inl"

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
    // Binding inspects both complete endpoint types, which themselves contain Signal descriptors.
    inline std::pair<Events::Subscriber*, Events::Connection> Signal::bind(const Value& source, std::string_view signal,
        const Value& target, std::string_view action, std::source_location from, Events::Subscriber* recipient)
    {
        if (!source.writable() || !target.writable())
            return {};
        if (!recipient && target.type()->subscriber)
            recipient = target.type()->subscriber(target);
        if (!recipient)
            return {};
        const auto* event = source.type()->findSignal(signal);
        const auto* method = target.type()->findAction(action);
        if (!event || !method || !event->compatible(*method))
            return {};
        return {recipient, event->listen(source, target, *method, from)};
    }

    /**
     * @ingroup reflection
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
            if constexpr (std::derived_from<T, Events::Subscriber>)
                result.subscriber = [](const Value& value) -> Events::Subscriber* { return value.edit<T>(); };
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
}
