/**
 * @file
 * @brief Match reflected creation settings to authored values on a live object.
 * @ingroup world
 */
#pragma once

#include "../Reflection/PropertyBinding.hpp"
#include <optional>
#include <string>
#include <vector>

// Capture walks the options schema. Extra live properties such as runtime IDs are ignored.
namespace Framework
{
    /**
     * @brief Reusable mapping from a concrete object's shared properties into its nested options.
     * @ingroup world
     * Unkeyed option groups provide structure. A shared property ends traversal and copies
     * its entire typed value. This preserves the value's normal resource and copy semantics.
     * Only descriptors are cached. No mapping keeps an instance or its options alive.
     */
    class ObjectCapture
    {
    public:
        /**
         * @param live Concrete object description including inherited properties.
         * @param options Named configuration whose registered fields must be reconstructed.
         * @throws std::logic_error For missing, ambiguous or non-writable option mappings.
         */
        ObjectCapture(const Reflection::Type& live, const Reflection::Type& options)
        {
            mapGroup(live, options, std::nullopt, std::string(options.name()));
        }

        /**
         * @param live Read-only source instance.
         * @param options Fresh writable settings. Discard them if a write fails.
         * @throws std::logic_error If a registered getter, owner or destination rejects transfer.
         */
        void apply(const Reflection::Value& live, const Reflection::Value& options) const
        {
            for (const auto& field : fields)
            {
                const auto owner = field.parent ? field.parent->read(options) : options;
                if (!field.destination->copyFrom(owner, *field.source, live))
                    throw std::logic_error("Could not capture " + field.path);
            }
        }

    private:
        /// One assignment from the live object into its options or a nested option group.
        struct Field
        {
            const Reflection::Property* source; ///< Direct or inherited live member or getter.
            const Reflection::Property* destination; ///< Writable option sharing the same typed key.
            std::optional<Reflection::PropertyBinding> parent; ///< Empty for root-level options.
            std::string path; ///< Full destination name for validation and capture failures.
        };

        /**
         * @brief Validate every registered option before copying any values.
         * @param live Source type, unchanged as we descend through the options.
         * @param group Current options structure.
         * @param parent Borrowed path to this group, empty at the root.
         * @param prefix Diagnostic path to this group.
         */
        void mapGroup(const Reflection::Type& live, const Reflection::Type& group,
                      const std::optional<Reflection::PropertyBinding>& parent, const std::string& prefix)
        {
            if (group.properties().empty())
                throw std::logic_error("No shared property or reflected option group at " + prefix);

            for (const auto& option : group.properties())
            {
                const auto path = prefix + "." + std::string(option.name());
                if (!option.writable())
                    throw std::logic_error("Read-only capture destination: " + path);

                if (!option.hasDefinition())
                {
                    if (!option.isMember())
                        throw std::logic_error("Expected a stored option group at " + path);
                    const Reflection::PropertyBinding nested(option, parent ? &*parent : nullptr);
                    mapGroup(live, option.type(), nested, path);
                    continue;
                }

                const auto* source = live.find(option.name());
                if (!source || !option.sharesDefinition(*source))
                    throw std::logic_error("No matching shared property on " + std::string(live.name()) +
                                           " for " + path);
                for (const auto& previous : fields)
                    if (previous.source == source)
                        throw std::logic_error("Ambiguous capture destinations: " + previous.path + " and " + path);
                fields.push_back({source, &option, parent, path});
            }
        }

        std::vector<Field> fields; ///< Validated transfers in configuration declaration order.
    };
}
