/**
 * @file
 * @brief Editor captions and compact formatting shared by the inspector and console.
 * @ingroup sandbox
 */
#pragma once

#include "../framework/World/Object2D.hpp"
#include <SDL3/SDL_render.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>
#include <string_view>

/** @brief Presentation rules for reflected values. No object or widget ownership.
 *  @ingroup sandbox
 */
namespace PropertyDisplay
{
    /**
     * @brief Split camel-case keys and preserve familiar abbreviations.
     * @param key Property or type name from the description.
     * @return Human-readable heading or row caption.
     */
    inline std::string caption(std::string_view key)
    {
        if (key == "id")
            return "ID";
        if (key == "zIndex")
            return "Z-index";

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
     * @param type Reflected property type.
     * @return True for structures to expand. Points, colours and world IDs occupy one row each.
     */
    inline bool grouped(const Reflection::Type& type)
    {
        return !type.properties().empty() && type.native() != typeid(SDL_FPoint) &&
               type.native() != typeid(SDL_Color) && type.native() != typeid(Framework::ObjectID);
    }

    /**
     * @param number Scalar before rounding to two decimal places.
     * @return Positive zero for magnitudes that would display as negative zero.
     */
    inline double roundedZero(double number)
    {
        return number > -0.005 && number < 0.005 ? 0.0 : number;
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
     * @param owner Type containing this property. Units depend on the owning structure.
     * @param field Registered property being displayed.
     * @param value Fresh read of the property, borrowed only for this call.
     * @return Single-line UTF-8 text, or a placeholder for unavailable or opaque values.
     */
    inline std::string format(const Reflection::Type& owner, const Reflection::Property& field,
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
        if (auto* integer = value.get<int>())
            return std::to_string(*integer);
        if (auto* integer = value.get<unsigned>())
            return std::to_string(*integer);
        if (auto* id = value.get<Framework::ObjectID>())
            return std::to_string(id->index) + " / " + std::to_string(id->generation);
        if (auto* texture = value.get<SDL_Texture*>())
            return *texture ? "Loaded" : "None";

        char buffer[96];
        if (auto* point = value.get<SDL_FPoint>())
            std::snprintf(buffer, sizeof buffer, "%.2f, %.2f", roundedZero(point->x), roundedZero(point->y));
        else if (auto* colour = value.get<SDL_Color>())
            std::snprintf(buffer, sizeof buffer, "#%02X%02X%02X%02X", unsigned(colour->r),
                          unsigned(colour->g), unsigned(colour->b), unsigned(colour->a));
        else if (auto* number = value.get<double>())
        {
            const bool degrees = owner.native() == typeid(Framework::Transform2D) && field.name() == "rotation";
            std::snprintf(buffer, sizeof buffer, degrees ? "%.2f°" : "%.2f", roundedZero(*number));
        }
        else if (auto* number = value.get<float>())
            std::snprintf(buffer, sizeof buffer, "%.2f", roundedZero(*number));
        else
            return "—";
        return buffer;
    }
}
