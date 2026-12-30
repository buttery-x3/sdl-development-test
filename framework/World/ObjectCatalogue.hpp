/**
 * @file
 * @brief Discover application-selected types and edit their options before world creation.
 * @ingroup world
 */
#pragma once

#include "ObjectDefinition.hpp"
#include <deque>

// Each catalogue entry owns the application's default definition for one object type.
namespace Framework
{
    template<class W> class ObjectCatalogue;

    /**
     * @brief One named choice with application-specific defaults.
     * @ingroup world
     * @tparam W Destination world type.
     */
    template<class W>
    class ObjectType
    {
        friend class ObjectCatalogue<W>;

    public:
        /// @return Case-sensitive reflected object name used for lookup.
        std::string_view name() const { return defaults.typeName(); }
        /// @return Validated live description, available even before the first instance.
        const Reflection::Type& objectType() const { return defaults.objectType(); }
        /// @return Configuration description, including its nested property groups.
        const Reflection::Type& optionsType() const { return defaults.optionsType(); }
        /// @return Independent copy of the application defaults, usable after catalogue destruction.
        ObjectDefinition<W> createDefinition() const { return defaults; }

    private:
        /// @param initial Validated configuration to copy for each new definition.
        explicit ObjectType(ObjectDefinition<W> initial) : defaults(std::move(initial)) {}

        ObjectDefinition<W> defaults; ///< Owned prototype, never exposed for editing.
    };

    /**
     * @brief Ordered selection of types an application offers for runtime creation.
     * @ingroup world
     * @tparam W Concrete world providing create<T>().
     * @code
     * auto catalogue = Framework::ObjectCatalogue<Framework::World2D>::create<Framework::Object2D>();
     * catalogue.add<Framework::Sprite>({.object = {.name = "New Sprite"}});
     * auto definition = catalogue.find("Sprite")->createDefinition();
     * definition.properties().read("visual").set(Framework::Visual2D::zIndexProperty, 10);
     * auto& sprite = definition.instantiate(world);
     * @endcode
     */
    template<class W>
    class ObjectCatalogue
    {
        static_assert(std::derived_from<W, World>, "A catalogue requires a world");

    public:
        /**
         * @tparam T Concrete choices in display order.
         * @return Catalogue using each type's default-constructed options.
         */
        template<class... T>
        static ObjectCatalogue create()
        {
            ObjectCatalogue catalogue;
            (catalogue.add<T>(), ...);
            return catalogue;
        }

        /**
         * @brief Validate the choice before publishing it. No world instance is needed.
         * @tparam T Concrete reflected object supported by W.
         * @param defaults Copied into each new definition. Resource acquisition waits for world creation.
         * @throws std::logic_error For invalid descriptions or duplicate object names.
         */
        template<std::derived_from<Object> T>
        void add(const typename T::Options& defaults = {})
        {
            auto definition = ObjectDefinition<W>::template create<T>(defaults);
            if (find(definition.typeName()))
                throw std::logic_error("Duplicate catalogue name: " + std::string(definition.typeName()));
            entries.push_back(ObjectType<W>(std::move(definition)));
        }

        /// @return Choices in insertion order. Adding entries preserves references but invalidates iterators.
        const std::deque<ObjectType<W>>& types() const { return entries; }

        /**
         * @param name Exact reflected object name.
         * @return Borrowed choice or nullptr if this application does not offer the type.
         */
        const ObjectType<W>* find(std::string_view name) const
        {
            for (const auto& entry : entries)
                if (entry.name() == name)
                    return &entry;
            return nullptr;
        }

    private:
        std::deque<ObjectType<W>> entries; ///< Stable entry addresses as choices are appended.
    };
}
