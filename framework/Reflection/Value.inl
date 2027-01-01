/**
 * @file
 * @brief Value operations requiring complete type and member descriptions.
 * @ingroup reflection
 */
#pragma once

#include "Type.hpp"
#include <array>

// Resolve requested members through the registered type while preserving view access and ownership.
namespace Reflection
{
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

    template<class... Args>
    bool Value::invoke(std::string_view key, const Args&... args) const
    {
        const auto* method = type() ? type()->findAction(key) : nullptr;
        if (!method)
            return false;
        const std::array<Value, sizeof...(Args)> arguments{view(args)...};
        return method->invoke(*this, arguments);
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
}
