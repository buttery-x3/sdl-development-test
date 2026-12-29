/**
 * @file
 * @brief Optional descriptions and numeric rules shared by reflected property consumers.
 * @ingroup reflection
 */
#pragma once

#include <cmath>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace Reflection
{
    /** @addtogroup reflection
     *  @{
     */

    /// Unit of the stored scalar. Displaying a suffix never changes the stored value.
    enum class Unit { None, Degrees, Seconds, Pixels };

    /// Inclusive bounds checked by Property::set. Either end may be omitted.
    struct NumericLimits
    {
        std::optional<double> minimum = {}; ///< Lowest permitted value, in the property's units.
        std::optional<double> maximum = {}; ///< Highest permitted value, in the property's units.

    private:
        // Only Property::set knows the input type matches the validated bounds.
        friend class Property;

        /**
         * @brief Compare floating bounds at the property's precision, e.g. 0.1f against 0.1.
         * @tparam T Exact input type checked by Property::set.
         * @param input Candidate replacement. Non-numeric fields cannot register limits.
         * @return False outside either bound, including NaN when any bound is present.
         */
        template<class T> bool accepts(const T& input) const
        {
            if constexpr (std::is_arithmetic_v<T>)
                return (!minimum || input >= static_cast<T>(*minimum)) &&
                       (!maximum || input <= static_cast<T>(*maximum));
            return true;
        }
    };

    /// Suggested control travel. Direct entry can go beyond either endpoint within the limits.
    struct NumericRange
    {
        double minimum; ///< Lower endpoint in stored units.
        double maximum; ///< Upper endpoint, strictly greater than minimum.
    };

    /// Editing hints do not round, snap or clamp writes.
    struct NumericMetadata
    {
        NumericLimits limits = {}; ///< Restrictions for reflected assignment to this property.
        std::optional<NumericRange> range = {}; ///< Optional finite interval for a slider.
        std::optional<double> step = {}; ///< Suggested positive increment for adjustment controls.
        /// Decimal places for display only. Omit for the consumer default. Maximum is
        /// std::numeric_limits<T>::max_digits10 (zero for integers).
        std::optional<unsigned> precision = {};
    };

    /**
     * @brief Owned by the registered property and shared across instances.
     * @code
     * type.property("rotation", &Transform2D::rotation, {
     *     .unit = Reflection::Unit::Degrees,
     *     .numeric = {.range = Reflection::NumericRange{0, 360}, .step = 1, .precision = 2}
     * });
     * @endcode
     */
    struct PropertyMetadata
    {
        std::string displayName = {}; ///< Empty lets the consumer derive a caption from the stable key.
        std::string description = {}; ///< Optional user-facing help.
        Unit unit = Unit::None; ///< Scalar measurement, independent of display conventions.
        NumericMetadata numeric = {}; ///< Scalar constraints and suggestions, excluding booleans.

        /**
         * @brief Check once at registration, before publishing a property.
         * @tparam V Declared property type. Integral endpoints and steps must be whole numbers.
         * @param key Property name included in diagnostics.
         * @throws std::logic_error For incompatible, non-finite or contradictory settings.
         */
        template<class V> void validate(const std::string& key) const
        {
            using T = std::remove_cv_t<V>;
            const auto& [limits, range, step, precision] = numeric;
            const auto& [low, high] = limits;
            if constexpr (!std::is_arithmetic_v<T> || std::is_same_v<T, bool>)
            {
                if (unit != Unit::None || low || high || range || step || precision)
                    throw std::logic_error("Numeric metadata requires a numeric property: " + key);
            }
            else
            {
                // Exclusive upper bound avoids rounding a 64-bit integer maximum up to 2^63 or 2^64.
                const auto representable = [](double value) {
                    if constexpr (std::is_integral_v<T>)
                        return std::trunc(value) == value && value >= std::numeric_limits<T>::lowest() &&
                               value < std::ldexp(1.0, std::numeric_limits<T>::digits);
                    else
                        return std::isfinite(value) && std::abs(value) <= std::numeric_limits<T>::max();
                };
                if ((low && !representable(*low)) || (high && !representable(*high)) ||
                    (low && high && *low > *high))
                    throw std::logic_error("Invalid numeric limits: " + key);
                if (range && (!representable(range->minimum) || !representable(range->maximum) ||
                              static_cast<T>(range->minimum) >= static_cast<T>(range->maximum) ||
                              (low && range->minimum < *low) || (high && range->maximum > *high)))
                    throw std::logic_error("Invalid editing range: " + key);
                if (step && (!representable(*step) || static_cast<T>(*step) <= 0))
                    throw std::logic_error("Invalid numeric step: " + key);
                if (precision && *precision > std::numeric_limits<T>::max_digits10)
                    throw std::logic_error("Invalid decimal precision: " + key);
            }
        }
    };

    /** @} */
}
