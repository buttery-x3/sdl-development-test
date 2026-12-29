/**
 * @file
 * @brief Shared typed keys for properties exposed by multiple owners.
 * @ingroup reflection
 */
#pragma once

#include "PropertyMetadata.hpp"
#include <memory>
#include <string>

// Definitions describe meaning. Each builder supplies its own member or accessors.
namespace Reflection
{
    /**
     * @brief Immutable property identity and editing rules shared across registrations.
     * @ingroup reflection
     * @tparam T Exact unqualified property value type.
     * Declare once beside the concept's owner. Copies retain the same identity, while
     * independently declared definitions with identical names and types remain distinct.
     * The token is process-local. Use the name for dynamic access and external data.
     * @code
     * inline static const Reflection::PropertyDefinition<int> zIndexProperty{
     *     .name = "zIndex", .metadata = {.displayName = "Z-index", .numeric = {.step = 1}}
     * };
     * @endcode
     */
    template<class T>
    struct PropertyDefinition
    {
        using ValueType = T; ///< Type required by the binding and by typed writes.
        const std::string name; ///< Registered key within each owner.
        const PropertyMetadata metadata = {}; ///< Shared rules, validated when bound.
        const std::shared_ptr<const void> identity = std::make_shared<const char>(); ///< Unique token retained by descriptors.
    };
}
