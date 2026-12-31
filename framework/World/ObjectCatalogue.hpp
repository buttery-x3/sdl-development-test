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
        /// @return Independent copy of the application's creation preset, including its asset IDs.
        ObjectDefinition<W> createDefinition() const { return defaults; }

        /**
         * @brief Start from the concrete C++ options defaults when reading external data.
         * @return Independent settings without the application's creation preset.
         * @throws std::logic_error If the type requires explicit initial settings.
         */
        ObjectDefinition<W> createDefaultDefinition() const
        {
            if (!makeDefault)
                throw std::logic_error("No default configuration for " + std::string(name()));
            return makeDefault();
        }

    private:
        using Factory = ObjectDefinition<W> (*)(); ///< Retains the concrete type after registration.

        /// @param initial Validated configuration for interactive creation.
        /// @param factory Fresh C++ defaults, or null for preset-only types.
        ObjectType(ObjectDefinition<W> initial, Factory factory)
            : defaults(std::move(initial)), makeDefault(factory) {}

        ObjectDefinition<W> defaults; ///< Owned prototype, never exposed for editing.
        Factory makeDefault; ///< Stateless factory independent of the preset's values.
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
         * @param defaults Preset copied by createDefinition(). Loading uses createDefaultDefinition().
         * @throws std::logic_error For invalid descriptions or duplicate object names.
         */
        template<std::derived_from<Object> T>
        void add(const typename T::Options& defaults = {})
        {
            auto definition = ObjectDefinition<W>::template create<T>(defaults);
            if (find(definition.typeName()))
                throw std::logic_error("Duplicate catalogue name: " + std::string(definition.typeName()));
            typename ObjectType<W>::Factory factory = nullptr;
            if constexpr (std::is_default_constructible_v<typename T::Options>)
                factory = [] { return ObjectDefinition<W>::template create<T>(); };
            entries.push_back(ObjectType<W>(std::move(definition), factory));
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
