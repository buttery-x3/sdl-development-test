/**
 * @file
 * @brief Versioned scene documents shared by the editor and runtime applications.
 * @ingroup serialization
 */
#pragma once

#include "ObjectCatalogue.hpp"
#include "Scene2D.hpp"
#include "../Serialization/Json.hpp"
#include <algorithm>
#include <initializer_list>
#include <string_view>
#include <unordered_set>

// Scene structure belongs to the world layer. Reflected groups supply the object-specific fields.
namespace Framework
{
    /**
     * @brief Read and write complete Scene2D documents in memory.
     * @ingroup world serialization
     * Version 1 stores definitions in creation order. Each entry identifies a concrete
     * type and its options. Runtime handles, loaded assets and editor state stay out.
     * File access, resource activation and world replacement belong to the caller.
     * @code
     * auto scene = Framework::Scene2D::capture(world);
     * auto text = Framework::SceneSerialization::write(scene, {.pretty = true});
     * auto restored = Framework::SceneSerialization::read(text, catalogue);
     * restored.instantiate(preview);
     * @endcode
     */
    class SceneSerialization
    {
    public:
        /**
         * @param scene Ordered definitions to save. No catalogue or active renderer is needed.
         * @param options Compact by default. Pretty printing affects only whitespace.
         * @return UTF-8 JSON with all registered settings, including defaults.
         * @throws Serialization::Error If a reflected property cannot be saved.
         * @throws Json::Error If JSON encoding fails.
         */
        static std::string write(const Scene2D& scene, Json::WriteOptions options = {})
        {
            Json::Builder document;
            auto root = document.createObject();
            root.set("format", format);
            root.set("version", version);
            auto objects = root.addArray("objects");
            for (const auto& definition : scene.definitions())
            {
                auto entry = objects.appendObject();
                entry.set("type", definition.typeName());
                Serialization::Json::write(definition.properties(), entry.addObject("options"));
            }
            return document.write(options);
        }

        /**
         * @brief Resolve case-sensitive type names and restore fresh definitions in file order.
         * @param text One complete UTF-8 scene. All envelope keys are required exactly once.
         * @param catalogue Types supported by this application. Omitted settings use C++
         * defaults independently of the presets offered by its Create window.
         * @return Independent scene. No objects are instantiated or assets opened.
         * @throws Json::Error On syntax, missing fields, wrong JSON kinds or numeric overflow.
         * @throws Serialization::Error On incompatible documents, unknown or duplicate keys,
         * unsupported types or rejected settings. A failure discards all partial definitions.
         */
        static Scene2D read(std::string_view text, const ObjectCatalogue<World2D>& catalogue)
        {
            auto root = Json::Document::parse(text).root();
            if (root.at("format").asString() != format)
                throw Serialization::Error("$.format", "Expected Scene2D");
            if (root.at("version").as<int>() != version)
                throw Serialization::Error("$.version", "Unsupported Scene2D version");
            checkKeys(root, {"format", "version", "objects"});

            Scene2D scene;
            for (auto entry : root.at("objects").elements())
            {
                checkKeys(entry, {"type", "options"});
                auto definition = makeDefinition(entry.at("type"), catalogue);
                Serialization::Json::read(entry.at("options"), definition.properties());
                scene.add(std::move(definition));
            }
            return scene;
        }

    private:
        static constexpr std::string_view format = "Scene2D"; ///< Identifies this document family.
        static constexpr int version = 1; ///< Only version currently understood.

        /// @brief Reject ambiguous or unrecognised structure. Required fields use at() separately.
        /// @param object Root or entry whose member names must be unique.
        /// @param keys Allowed names in this version.
        static void checkKeys(const Json::Value& object, std::initializer_list<std::string_view> keys)
        {
            std::unordered_set<std::string> seen;
            for (const auto& [key, value] : object.members())
            {
                if (std::find(keys.begin(), keys.end(), key) == keys.end())
                    throw Serialization::Error(value.path(), "Unknown scene field");
                if (!seen.insert(key).second)
                    throw Serialization::Error(value.path(), "Duplicate scene field");
            }
        }

        /// @param type Input type name, including the location of its array entry.
        /// @param catalogue Application-provided set of compatible object factories.
        /// @return A new definition ready to receive its reflected settings.
        static Scene2D::Definition makeDefinition(const Json::Value& type,
                                                  const ObjectCatalogue<World2D>& catalogue)
        {
            const auto name = type.asString();
            const auto* choice = catalogue.find(name);
            if (!choice)
                throw Serialization::Error(type.path(), "Unknown object type: " + name);
            try
            {
                return choice->createDefaultDefinition();
            }
            catch (const std::logic_error& error)
            {
                throw Serialization::Error(type.path(), error.what());
            }
        }
    };
}
