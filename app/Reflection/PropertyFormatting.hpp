/**
 * @file
 * @brief Editor captions and compact formatting shared by the inspector and console.
 * @ingroup app_reflection
 */
#pragma once

#include "../../framework/World/Object2D.hpp"
#include <SDL3/SDL_render.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <limits>
#include <string>
#include <string_view>

/**
 * @defgroup app_reflection Property formatting
 * @ingroup sandbox
 * @brief Choose captions, grouping, units and readable values for reflected data.
 */

// Editor captions and compact formatting shared by the inspector and console.
namespace Editor
{
    /** @brief Presentation rules for reflected values. No object or widget ownership.
     *  @ingroup app_reflection
     */
    namespace PropertyFormatting
    {
        /** @addtogroup app_reflection
         * @{
         */
        /**
         * @brief Split camel-case keys when no explicit caption is available.
         * @param key Property or type name from the description.
         * @return Human-readable heading or row caption.
         */
        inline std::string caption(std::string_view key)
        {
            std::string result;
            unsigned char previous = 0;
            for (unsigned char c : key)
            {
                if (c == '_')
                    result += ' ';
                else
                {
                    const bool boundary = std::islower(previous) && (std::isupper(c) || std::isdigit(c));
                    if (boundary)
                        result += ' ';
                    result += static_cast<char>(result.empty() ? std::toupper(c) :
                                                boundary ? std::tolower(c) : c);
                }
                previous = c;
            }
            return result;
        }

        /**
         * @param property Registered field, including inherited presentation metadata.
         * @return Explicit caption or a readable form of the stable key.
         */
        inline std::string caption(const Reflection::Property& property)
        {
            const auto& name = property.metadata().displayName;
            return name.empty() ? caption(property.name()) : name;
        }

        /**
         * @param type Reflected property type.
         * @return True for structures to expand. Points, colours and world IDs occupy one row each.
         */
        inline bool grouped(const Reflection::Type& type)
        {
            return !type.properties().empty() && type.native() != typeid(SDL_FPoint) &&
                   type.native() != typeid(SDL_Color) && type.native() != typeid(Framework::ObjectID);
        }

        /**
         * @param number Scalar in stored units.
         * @param precision Number of decimal places. Points retain the two-place default.
         * @return Fixed-point text with a minus removed only when the displayed value is zero.
         */
        inline std::string decimal(double number, unsigned precision = 2)
        {
            // Allow for the full integer part of a finite double, sign, separator and terminator.
            char buffer[std::numeric_limits<double>::max_exponent10 +
                        std::numeric_limits<double>::max_digits10 + 5];
            std::snprintf(buffer, sizeof buffer, "%.*f", static_cast<int>(precision), number);
            std::string result(buffer);
            if (result.starts_with('-') && result.find_first_not_of("0.", 1) == std::string::npos)
                result.erase(0, 1);
            return result;
        }

        /**
         * @param unit Measurement declared on the scalar property.
         * @return Display suffix without any numeric conversion.
         */
        inline const char* suffix(Reflection::Unit unit)
        {
            switch (unit)
            {
                case Reflection::Unit::Degrees: return "°";
                case Reflection::Unit::Seconds: return " s";
                case Reflection::Unit::Pixels: return " px";
                default: return "";
            }
        }

        /**
         * @param text UTF-8 property contents.
         * @return One line of display text, with a dash for an empty value.
         */
        inline std::string singleLine(std::string_view text)
        {
            if (text.empty())
                return "—";
            std::string result(text);
            std::replace_if(result.begin(), result.end(), [](unsigned char c) { return c < 32; }, ' ');
            return result;
        }

        /**
         * @brief Format a leaf without exposing raw pointer addresses.
         * @param field Registered property being displayed.
         * @param value Fresh read of the property, borrowed only for this call.
         * @return Single-line UTF-8 text, or a placeholder for unavailable or opaque values.
         */
        inline std::string format(const Reflection::Property& field,
                                  const Reflection::Value& value)
        {
            if (!value)
                return "Unavailable";
            if (auto* text = value.get<std::string>())
                return singleLine(*text);
            if (auto* text = value.get<std::string_view>())
                return singleLine(*text);
            if (auto* flag = value.get<bool>())
                return *flag ? "True" : "False";
            const auto& metadata = field.metadata();
            const auto unit = suffix(metadata.unit);
            if (auto* channel = value.get<Uint8>())
                return std::to_string(*channel) + unit;
            if (auto* integer = value.get<int>())
                return std::to_string(*integer) + unit;
            if (auto* integer = value.get<unsigned>())
                return std::to_string(*integer) + unit;
            if (auto* id = value.get<Framework::ObjectID>())
                return std::to_string(id->index) + " / " + std::to_string(id->generation);
            if (auto* asset = value.get<Framework::ResourceReference>())
                return asset->id().empty() ? "None" : asset->id().path();

            if (auto* point = value.get<SDL_FPoint>())
                return decimal(point->x) + ", " + decimal(point->y);
            if (auto* colour = value.get<SDL_Color>())
            {
                char buffer[10];
                std::snprintf(buffer, sizeof buffer, "#%02X%02X%02X%02X", unsigned(colour->r),
                              unsigned(colour->g), unsigned(colour->b), unsigned(colour->a));
                return buffer;
            }
            const auto precision = metadata.numeric.precision.value_or(2);
            if (auto* number = value.get<double>())
                return decimal(*number, precision) + unit;
            if (auto* number = value.get<float>())
                return decimal(*number, precision) + unit;
            return "—";
        }
        /** @} */
    }
}
