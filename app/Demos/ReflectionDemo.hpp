/**
 * @file
 * @brief One-shot console inspection of the sandbox sparks through their Object base.
 * @ingroup app_demos
 */
#pragma once

#include "../Reflection/PropertyFormatting.hpp"
#include "../../framework/World/Sprite.hpp"
#include "../World/ObjectCatalogue.hpp"
#include <SDL3/SDL_log.h>
#include <string>

/**
 * @defgroup app_demos Demonstrations
 * @ingroup sandbox
 * @brief Exercise graphics, world lifetime and reflection in isolation.
 */

// One-shot console inspection of the sandbox sparks through their Object base.
namespace Editor
{
    /** @brief Example consumer of runtime metadata. Formatting lives outside the framework.
     *  @ingroup app_demos
     */
    namespace ReflectionDemo
    {
        /** @addtogroup app_demos
         * @{
         */
        /**
         * @brief Discover choices before any live objects exist and instantiate an edited copy in isolation.
         * @param catalogue The same choices offered by Create.
         * @param spark Loaded application texture borrowed until the temporary world is released.
         */
        inline void runCatalogue(const ObjectCatalogue& catalogue, const Graphics::Texture* spark)
        {
            using namespace Framework;
            for (const auto& type : catalogue.types())
                SDL_Log("Catalogue: %s uses %s before creation", type.name().data(), type.optionsType().name().data());

            const auto* type = catalogue.find("Sprite");
            if (!type)
                throw std::logic_error("Catalogue demo could not find Sprite");

            auto draft = type->createDefinition();
            auto properties = draft.properties();
            const bool edited = properties.read("object").set(Object::nameProperty, std::string{"Test Spark"}) &&
                                properties.read("visual").set(Visual2D::zIndexProperty, 25);
            const auto saved = draft;
            const bool renamed = properties.read("object").set(Object::nameProperty, std::string{"Later edit"});
            const auto fresh = type->createDefinition();
            auto defaults = fresh.properties();
            const bool independent = defaults.read("object").read(Object::nameProperty) == "New Sprite" &&
                                     defaults.read("visual").read(Visual2D::zIndexProperty) == 0;

            World2D preview;
            const bool copied = renamed && saved.typeName() == type->name() &&
                                &saved.optionsType() == &type->optionsType() &&
                                !saved.properties().read("object").writable() &&
                                saved.properties().read("object").read(Object::nameProperty) == "Test Spark";
            auto& created = saved.instantiate(preview);
            const auto* sprite = dynamic_cast<const Sprite*>(&created);
            // Draft identity survives submission. The live field alone follows subsequent assignments.
            using Image = ResourceRef<Graphics::Texture>;
            auto field = properties.read("appearance").read("texture");
            const auto* image = field.get<Image>();
            auto live = Reflection::view(created).read("appearance");
            const bool activated = sprite && image && !image->active() && spark &&
                                   sprite->appearance.texture.get() == spark &&
                                   live.set("texture", Image{}) && !sprite->appearance.texture &&
                                   live.set("texture", *image) && sprite->appearance.texture.get() == spark;
            const bool passed = edited && independent && copied && activated && sprite->name == "Test Spark" &&
                                sprite->zIndex() == 25 &&
                                &created.reflectedType() == &type->objectType() && preview.count() == 1;
            SDL_Log("Catalogue: defaults, independent definitions, nested edits, texture activation and world creation %s",
                    passed ? "passed" : "FAILED");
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
                if (PropertyFormatting::grouped(*value.type()))
                    inspect(value, path + ".");
                else
                    SDL_Log("  %s = %s [%s]", path.c_str(),
                            PropertyFormatting::format(property, value).c_str(),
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
            const auto orange = ObjectDefinition::capture(first);
            const auto blue = ObjectDefinition::capture(second);
            const auto current = object.read("zIndex");
            const bool checked = changed && *angle.get<double>() == 45.0 &&
                                 current.get<int>() && *current.get<int>() == 30 &&
                                 object.type() == other.type() && !object.set("id", *id) &&
                                 !object.set("zIndex", std::string("30"));
            const bool angleRestored = transform.set("rotation", initial);
            const bool depthRestored = object.set("zIndex", *original);
            SDL_Log("Reflection: nested edit, setter, shared type, read-only and wrong-type checks %s",
                    checked && angleRestored && depthRestored ? "passed" : "FAILED");

            // The saved values survive restoring the originals. Only live copies retain textures.
            const auto settings = orange.properties();
            const auto* options = settings.get<Framework::Sprite::Options>();
            Framework::World2D preview;
            auto* restored = dynamic_cast<Framework::Sprite*>(&orange.instantiate(preview));
            auto* otherCopy = dynamic_cast<Framework::Sprite*>(&blue.instantiate(preview));
            const bool captured = options && !options->appearance.texture.active() &&
                                  options->transform.rotation == 45.0 && options->visual.zIndex == 30 &&
                                  restored && otherCopy && restored->name == first.name &&
                                  otherCopy->name == second.name && restored->transform.rotation == 45.0 &&
                                  restored->zIndex() == 30 && restored->appearance.texture &&
                                  restored->appearance.texture.get() == otherCopy->appearance.texture.get();
            SDL_Log("Object capture: independent sprite options and preview instances %s",
                    captured ? "passed" : "FAILED");
        }
        /** @} */
    }
}
