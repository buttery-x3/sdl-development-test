/**
 * @file
 * @brief Optional descriptions and numeric rules shared by reflected property consumers.
 * @ingroup reflection
 */
#pragma once

#include "../Numeric.hpp"
#include <stdexcept>
#include <string>
#include <type_traits>

// Descriptions attach to a registered property so two fields of the same type can use different units.
namespace Reflection
{
    /**
     * @brief Unit of the stored scalar. Displaying a suffix never changes the stored value.
     * @ingroup reflection
     */
    enum class Unit { None, Degrees, Seconds, Pixels };

    /**
     * @ingroup reflection
     * @brief Owned by the registered property and shared across instances.
     * @code
     * type.property("rotation", &Transform2D::rotation, {
     *     .unit = Reflection::Unit::Degrees,
     *     .numeric = {.range = Framework::NumericRange{0, 360}, .step = 1, .precision = 2}
     * });
     * @endcode
     */
    struct PropertyMetadata
    {
        std::string displayName = {}; ///< Empty lets the consumer derive a caption from the stable key.
        std::string description = {}; ///< Optional user-facing help.
        Unit unit = Unit::None; ///< Scalar measurement, independent of display conventions.
        Framework::NumericSettings numeric = {}; ///< Scalar constraints and suggestions, excluding booleans.

        /**
         * @brief Check once at registration, before publishing a property.
         * @tparam V Declared property type. Integral endpoints and steps must be whole numbers.
         * @param key Property name included in diagnostics.
         * @throws std::logic_error For incompatible, non-finite or contradictory settings.
         */
        template<class V> void validate(const std::string& key) const
        {
            using T = std::remove_cv_t<V>;
            if constexpr (!std::is_arithmetic_v<T> || std::is_same_v<T, bool>)
                if (unit != Unit::None)
                    throw std::logic_error("Units require a numeric property: " + key);
            numeric.validate<V>(key);
        }
    };
}
