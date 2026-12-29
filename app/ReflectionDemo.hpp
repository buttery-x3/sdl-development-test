/**
 * @file
 * @brief One-shot console inspection of the sandbox sparks through their Object base.
 * @ingroup sandbox
 */
#pragma once

#include "../framework/World/Sprite.hpp"
#include <SDL3/SDL_log.h>
#include <string>

/** @brief Example consumer of runtime metadata. Formatting lives outside the framework.
 *  @ingroup sandbox
 */
namespace ReflectionDemo
{
    /**
     * @brief Format a leaf without dereferencing an opaque resource pointer.
     * @param value Live member or retained getter snapshot.
     * @return A printable value for the sandbox's data types.
     */
    inline std::string format(const Reflection::Value& value)
    {
        if (auto* text = value.get<std::string>())
            return *text;
        if (auto* flag = value.get<bool>())
            return *flag ? "true" : "false";
        if (auto* integer = value.get<int>())
            return std::to_string(*integer);
        if (auto* number = value.get<double>())
            return std::to_string(*number);
        if (auto* point = value.get<SDL_FPoint>())
            return std::to_string(point->x) + ", " + std::to_string(point->y);
        if (auto* colour = value.get<SDL_Color>())
            return std::to_string(colour->r) + ", " + std::to_string(colour->g) + ", " +
                   std::to_string(colour->b) + ", " + std::to_string(colour->a);
        if (auto* id = value.get<Framework::ObjectID>())
            return std::to_string(id->index) + "/" + std::to_string(id->generation);
        if (auto* texture = value.get<SDL_Texture*>())
            return *texture ? "loaded" : "missing";
        return "<opaque>";
    }

    /**
     * @brief List inherited and nested fields. Points, tints and identities share one line each.
     * @param owner Valid view for this traversal only.
     * @param prefix Parent path for the console.
     */
    inline void inspect(const Reflection::Value& owner, const std::string& prefix = {})
    {
        for (const auto& property : owner.type()->properties())
        {
            const auto value = property.read(owner);
            const auto path = prefix + std::string(property.name());
            if (!value)
                continue;
            if (!value.type()->properties().empty() && !value.get<SDL_FPoint>() &&
                !value.get<SDL_Color>() && !value.get<Framework::ObjectID>())
                inspect(value, path + ".");
            else
                SDL_Log("  %s = %s [%s]", path.c_str(), format(value).c_str(),
                        owner.writable() && property.writable() ? "editable" : "read-only");
        }
    }

    /**
     * @brief Exercise discovery, nested editing and a setter once, before the first render.
     * @param first Live sandbox visual, restored before returning.
     * @param second Another visual of the same concrete type.
     */
    inline void run(Framework::Object& first, Framework::Object& second)
    {
        const auto object = Reflection::view(first);
        const auto other = Reflection::view(second);
        SDL_Log("Reflection: %s through Object& (%u properties)", object.type()->name().data(),
                static_cast<unsigned>(object.type()->properties().size()));
        inspect(object);

        auto transform = object.read("transform");
        auto angle = transform.read("rotation");
        const auto depth = object.read("zIndex");
        const auto identity = object.read("id");
        const auto* original = depth.get<int>();
        const auto* id = identity.get<Framework::ObjectID>();
        if (!angle.get<double>() || !original || !id)
        {
            SDL_Log("Reflection: missing spark properties");
            return;
        }

        const double initial = *angle.get<double>();
        const bool changed = transform.set("rotation", 45.0) && object.set("zIndex", 30);
        const auto current = object.read("zIndex");
        const bool checked = changed && *angle.get<double>() == 45.0 &&
                             current.get<int>() && *current.get<int>() == 30 &&
                             object.type() == other.type() && !object.set("id", *id) &&
                             !object.set("zIndex", std::string("30"));
        const bool angleRestored = transform.set("rotation", initial);
        const bool depthRestored = object.set("zIndex", *original);
        SDL_Log("Reflection: nested edit, setter, shared type, read-only and wrong-type checks %s",
                checked && angleRestored && depthRestored ? "passed" : "FAILED");
    }
}
