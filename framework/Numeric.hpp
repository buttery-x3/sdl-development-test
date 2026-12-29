/**
 * @file
 * @brief Define numeric constraints and editing hints independently of reflection and UI.
 * @ingroup core
 *
 * Use the same Framework::NumericSettings for a property and its editor so they agree on
 * permitted values. Validate the settings once for the stored type, then check each candidate
 * against the limits. A control can suggest a smaller range without restricting direct entry.
 */
#pragma once

#include <cmath>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>

// These rules belong to Framework so a standalone control can use them without registering
// a property. The caller chooses the numeric type when validating the settings.
namespace Framework
{
    /**
     * @brief Inclusive bounds for individual values. Omit either end for a one-sided limit.
     * @ingroup core
     * Call accepts() before assignment. It rejects out-of-bounds input without changing it.
     */
    struct NumericLimits
    {
        std::optional<double> minimum = {}; ///< Lowest permitted value, in the property's units.
        std::optional<double> maximum = {}; ///< Highest permitted value, in the property's units.

        /**
         * @brief Compare floating bounds at the property's precision, e.g. 0.1f against 0.1.
         * @tparam T Numeric type used to validate these settings.
         * @param input Candidate replacement.
         * @pre Validate the owning NumericSettings for T before checking values.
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

    /**
     * @brief Suggested interval for a control such as a slider, in the stored value's units.
     * @ingroup core
     * Both endpoints must fit within the limits. Direct entry can go beyond this interval.
     */
    struct NumericRange
    {
        double minimum; ///< Lower endpoint in stored units.
        double maximum; ///< Upper endpoint, strictly greater than minimum.
    };

    /**
     * @brief Shared numeric rules for controls and reflected properties. Only limits restrict values.
     * @ingroup core
     * validate() checks the configuration itself. It does not round values to the display
     * precision, snap them to the step or enforce bounds on ordinary C++ assignments.
     * @code
     * Framework::NumericSettings angle{
     *     .range = Framework::NumericRange{.minimum = 0, .maximum = 360},
     *     .step = 1, .precision = 2
     * };
     * angle.validate<double>("rotation");
     * const bool allowed = angle.limits.accepts(-45.0); // true, outside the suggested range
     * @endcode
     */
    struct NumericSettings
    {
        NumericLimits limits = {}; ///< Hard bounds, independent of suggested control travel.
        std::optional<NumericRange> range = {}; ///< Optional finite interval for a slider.
        std::optional<double> step = {}; ///< Suggested positive increment for adjustment controls.
        /// Decimal places for display only. Omit for the consumer default. Maximum is
        /// std::numeric_limits<T>::max_digits10 (zero for integers).
        std::optional<unsigned> precision = {};

        /**
         * @brief Check the settings once before using them for values of the given type.
         * @tparam V Target value type. Integral endpoints and steps must be whole numbers.
         * @param key Field name included in diagnostics.
         * @throws std::logic_error For incompatible, non-finite or contradictory settings.
         */
        template<class V> void validate(const std::string& key) const
        {
            using T = std::remove_cv_t<V>;
            const auto& [low, high] = limits;
            if constexpr (!std::is_arithmetic_v<T> || std::is_same_v<T, bool>)
            {
                if (low || high || range || step || precision)
                    throw std::logic_error("Numeric settings require a numeric field: " + key);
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
}
