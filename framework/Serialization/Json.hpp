/**
 * @file
 * @defgroup serialization Serialization
 * @brief Convert reflected configuration values without registering a second set of fields.
 */
#pragma once

#include "../Json/Builder.hpp"
#include "../Json/Document.hpp"
#include "../Reflection/Reflection.hpp"
#include "../Resources/ResourceRef.hpp"
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_set>
#include <utility>

/// @ingroup serialization
/// Format-specific readers and writers consume the ordinary reflection descriptors.
namespace Serialization
{
    /**
     * @brief A property or value cannot be represented by the configuration.
     * @ingroup serialization
     * JSON syntax, primitive type and representation errors retain ::Json::Error.
     */
    class Error : public std::runtime_error
    {
    public:
        /// @param path Diagnostic location rooted at $.
        /// @param message Mapping or validation failure at this location.
        Error(std::string path, std::string message)
            : std::runtime_error(path + ": " + message), path(std::move(path)) {}

        std::string path; ///< Exact member that failed, including nested groups.
    };

    /**
     * @brief Serialize a reflected configuration as an object using its registered keys.
     * @ingroup serialization
     * Supply creation options rather than a live world object. All registered fields
     * must round-trip. Scalars can use accessors, while groups and resource references
     * must be writable members. Unregistered state stays outside the document.
     *
     * @code
     * Framework::Transform2D initial{.position = {10, 20}, .rotation = -45};
     * auto text = Serialization::Json::write(initial, {.pretty = true});
     * auto restored = Serialization::Json::read<Framework::Transform2D>(text);
     * @endcode
     */
    class Json
    {
    public:
        /**
         * @brief Write all reflected settings, including values equal to their defaults.
         * @tparam T Reflected configuration with at least one registered property.
         * @param configuration Source borrowed only for this call.
         * @param options Use compact JSON unless pretty printing is requested.
         * @return Independent UTF-8 document. Resources contribute only their path.
         * @throws Error On unsupported fields, read-only settings or hard limit violations.
         * @throws ::Json::Error On encoding failure, including non-finite numbers.
         */
        template<class T>
        static std::string write(const T& configuration, ::Json::WriteOptions options = {})
        {
            ::Json::Builder document;
            write(Reflection::view(configuration), document.createObject());
            return document.write(options);
        }

        /**
         * @brief Write a reflected group directly into a larger JSON tree.
         * @param configuration Readable configuration borrowed during this call.
         * @param destination Fresh empty object. Discard the document if a property fails.
         */
        static void write(const Reflection::Value& configuration, ::Json::MutableValue destination)
        {
            writeGroup(configuration, destination, destination.path());
        }

        /**
         * @brief Start with C++ defaults and apply only members present in the document.
         * @tparam T Default-constructible reflected configuration.
         * @param text Complete UTF-8 object. Duplicate and unknown keys are errors.
         * @return Independent configuration. A failure discards the partial result.
         * @throws ::Json::Error On syntax errors, wrong JSON kinds or numeric overflow.
         * @throws Error On mapping failures, rejected settings or invalid asset paths.
         */
        template<class T>
        static T read(std::string_view text)
        {
            auto document = ::Json::Document::parse(text);
            T result{};
            read(document.root(), Reflection::view(result));
            return result;
        }

        /**
         * @brief Populate draft settings directly from a parsed subtree.
         * @param source Object whose members override the supplied defaults.
         * @param configuration Writable, isolated draft. Earlier assignments can have
         * succeeded when a later property fails, so discard the draft on error.
         */
        static void read(const ::Json::Value& source, const Reflection::Value& configuration)
        {
            if (!configuration.writable())
                throw Error(source.path(), "Expected a writable configuration");
            readGroup(source, configuration);
        }

    private:
        /**
         * @brief Recover the exact C++ scalar type for both reading and writing.
         * @tparam Visit Callable with a templated call operator accepting the matched type.
         * @param type Registered property type. Aliases such as Uint8 match their native type.
         * @param visit Called once on a match. Groups and resources use separate handling.
         * @return True if this property is a supported scalar.
         */
        template<class Visit>
        static bool visitScalar(const Reflection::Type& type, Visit visit)
        {
            // Keep this list in one place. Property::set requires the exact declared type.
            auto match = [&]<class T>(std::type_identity<T>) {
                if (type.native() != typeid(T))
                    return false;
                visit.template operator()<T>();
                return true;
            };
            return match(std::type_identity<bool>{}) || match(std::type_identity<std::string>{}) ||
                   match(std::type_identity<float>{}) || match(std::type_identity<double>{}) ||
                   match(std::type_identity<int>{}) || match(std::type_identity<unsigned>{}) ||
                   match(std::type_identity<signed char>{}) || match(std::type_identity<unsigned char>{}) ||
                   match(std::type_identity<short>{}) || match(std::type_identity<unsigned short>{}) ||
                   match(std::type_identity<long>{}) || match(std::type_identity<unsigned long>{}) ||
                   match(std::type_identity<long long>{}) || match(std::type_identity<unsigned long long>{});
        }

        /// @param group Current configuration or nested group.
        /// @param path Location to report instead of silently treating an opaque type as {}.
        static void requireGroup(const Reflection::Value& group, const std::string& path)
        {
            if (!group || group.type()->properties().empty())
                throw Error(path, "Expected a reflected configuration with registered properties");
        }

        /// @param field Registered property whose nested members need stable writable storage.
        /// @param path Location of the unsupported accessor.
        static void requireMember(const Reflection::Property& field, const std::string& path)
        {
            if (!field.isMember())
                throw Error(path, "Nested values require a stored member, not a getter snapshot");
        }

        /// @param group Borrowed reflected settings to visit in registration order.
        /// @param destination Empty output object in the current builder.
        /// @param path Path of this object for property errors.
        static void writeGroup(const Reflection::Value& group, ::Json::MutableValue destination,
                               const std::string& path)
        {
            requireGroup(group, path);
            for (const auto& field : group.type()->properties())
            {
                const auto key = field.name();
                const auto childPath = ::Json::memberPath(path, key);
                if (!field.writable())
                    throw Error(childPath, "Read-only property cannot be restored");

                const auto child = field.read(group);
                if (visitScalar(field.type(), [&]<class T> {
                    const auto* value = child.get<T>();
                    if (!value)
                        throw Error(childPath, "Cannot read registered property");
                    if (!field.metadata().numeric.limits.accepts(*value))
                        throw Error(childPath, "Value outside hard limits");
                    destination.set(key, *value);
                }))
                    continue;

                requireMember(field, childPath);
                if (const auto* asset = child.get<Framework::ResourceReference>())
                    destination.set(key, asset->id().path());
                else
                    writeGroup(child, destination.addObject(key), childPath);
            }
        }

        /// @param source Input object. An omitted member retains the enclosing C++ default.
        /// @param group Writable group inside the fresh configuration owned by read().
        static void readGroup(const ::Json::Value& source, const Reflection::Value& group)
        {
            requireGroup(group, source.path());
            std::unordered_set<std::string> seen;
            for (const auto& [key, input] : source.members())
            {
                const auto* field = group.type()->find(key);
                if (!field)
                    throw Error(input.path(), "Unknown property");
                if (!seen.insert(key).second)
                    throw Error(input.path(), "Duplicate property");
                if (!field->writable())
                    throw Error(input.path(), "Read-only property");

                if (visitScalar(field->type(), [&]<class T> {
                    const auto value = input.as<T>();
                    if (!field->set(group, value))
                        throw Error(input.path(), field->metadata().numeric.limits.accepts(value)
                            ? "Property rejected the value" : "Value outside hard limits");
                }))
                    continue;

                requireMember(*field, input.path());
                const auto child = field->read(group);
                if (!child.writable())
                    throw Error(input.path(), "Expected a writable configuration member");
                if (auto* asset = child.edit<Framework::ResourceReference>())
                    readResource(input, *asset);
                else
                    readGroup(input, child);
            }
        }

        /// @param input Asset-relative path, with an empty string for an unassigned reference.
        /// @param asset Typed draft field. Never activate a resource while decoding settings.
        static void readResource(const ::Json::Value& input, Framework::ResourceReference& asset)
        {
            try
            {
                asset.setID(Framework::ResourceID(input.asString()));
            }
            catch (const std::invalid_argument& error)
            {
                throw Error(input.path(), error.what());
            }
        }
    };
}
