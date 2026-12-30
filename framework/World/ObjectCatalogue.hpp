/**
 * @file
 * @brief Discover application-selected types and edit their options before world creation.
 * @ingroup world
 */
#pragma once

#include "World.hpp"
#include <deque>
#include <functional>
#include <string_view>
#include <type_traits>

// Catalogues describe available choices. Only submitting a draft touches a world.
namespace Framework
{
    template<class W> class ObjectCatalogue;

    /**
     * @brief Own one editable configuration independently of its catalogue and any world.
     * @ingroup world
     * @tparam W Concrete world accepting the selected type.
     * Moving transfers ownership without relocating the options. Destroying or replacing
     * the draft invalidates its views. Resource references copy their IDs without activating.
     */
    template<class W>
    class ObjectDraft
    {
        friend class ObjectCatalogue<W>;

        /// Keep the two operations that require the original C++ type together.
        struct Storage
        {
            /// Destroy the concrete options through the common interface.
            virtual ~Storage() = default;
            /// @return Borrowed view of the owned options.
            virtual Reflection::Value properties() = 0;
            /**
             * @param world Destination owner.
             * @return Newly created live object.
             */
            virtual Object& create(W& world) const = 0;
        };

        /**
         * @brief Pair the exact options type with its normal world creation call.
         * @tparam T Concrete object selected when adding the entry.
         */
        template<class T>
        struct TypedStorage final : Storage
        {
            /// @param defaults Initial settings copied separately for each draft.
            explicit TypedStorage(const typename T::Options& defaults) : options(defaults) {}

            /// @return Editable view into this draft alone.
            Reflection::Value properties() override { return Reflection::view(options); }

            /**
             * @param world Owner responsible for identity, lifetime and visual registration.
             * @return Borrowed reference to the created instance.
             */
            Object& create(W& world) const override { return world.template create<T>(options); }

            typename T::Options options; ///< Owned values with the normal copy semantics of T::Options.
        };

        /// @param storage Exclusive ownership of a fresh configuration.
        explicit ObjectDraft(std::unique_ptr<Storage> storage) : data(std::move(storage)) {}

        std::unique_ptr<Storage> data; ///< Empty only after ownership has moved elsewhere.

    public:
        /// @return Editable borrowed view, or an empty view after a move.
        Reflection::Value properties() { return data ? data->properties() : Reflection::Value{}; }

        /**
         * @brief Submit the current settings. Repeated submissions create distinct objects.
         * @param world Destination world. The draft retains its settings.
         * @return Borrowed live object. Use a handle across destruction sweeps.
         * @throws std::logic_error If the draft has been moved from.
         */
        Object& create(W& world) const
        {
            if (!data)
                throw std::logic_error("Cannot create from a moved object draft");
            return data->create(world);
        }
    };

    /**
     * @brief One catalogue choice with cached descriptions and a factory for fresh drafts.
     * @ingroup world
     * @tparam W Destination world type.
     */
    template<class W>
    class ObjectType
    {
        friend class ObjectCatalogue<W>;

    public:
        /// @return Case-sensitive reflected object name used for lookup.
        std::string_view name() const { return object->name(); }
        /// @return Validated live description, available even before the first instance.
        const Reflection::Type& objectType() const { return *object; }
        /// @return Configuration description, including its nested property groups.
        const Reflection::Type& optionsType() const { return *options; }
        /// @return Independent copy of the registered defaults, usable after catalogue destruction.
        ObjectDraft<W> createDraft() const { return makeDraft(); }

    private:
        /**
         * @param type Cached live description.
         * @param configuration Cached draft description.
         * @param factory Creates owned settings from captured defaults.
         */
        ObjectType(const Reflection::Type& type, const Reflection::Type& configuration,
                   std::function<ObjectDraft<W>()> factory)
            : object(&type), options(&configuration), makeDraft(std::move(factory)) {}

        const Reflection::Type* object; ///< Program-wide reflection cache.
        const Reflection::Type* options; ///< Program-wide options description.
        std::function<ObjectDraft<W>()> makeDraft; ///< Owns a copy of the application's defaults.
    };

    /**
     * @brief Ordered selection of types an application offers for runtime creation.
     * @ingroup world
     * @tparam W Concrete world providing create<T>().
     * @code
     * auto catalogue = Framework::ObjectCatalogue<Framework::World2D>::create<Framework::Object2D>();
     * catalogue.add<Framework::Sprite>({.object = {.name = "New Sprite"}});
     * auto draft = catalogue.find("Sprite")->createDraft();
     * draft.properties().read("visual").set(Framework::Visual2D::zIndexProperty, 10);
     * auto& sprite = draft.create(world);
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
         * @param defaults Copied into each new draft. Resource acquisition waits for world creation.
         * @throws std::logic_error For invalid descriptions or duplicate object names.
         */
        template<std::derived_from<Object> T>
        void add(const typename T::Options& defaults = {})
        {
            static_assert(std::derived_from<W, typename T::WorldType>, "Incompatible world for this object");
            static_assert(!std::is_abstract_v<T>, "A catalogue entry must be concrete");
            static_assert(std::is_copy_constructible_v<typename T::Options>, "Drafts must copy their defaults");

            const auto& type = World::objectType<T>();
            const auto& options = Reflection::typeOf<typename T::Options>();
            if (!options.hasExplicitName())
                throw std::logic_error("Missing reflected options name for " + std::string(type.name()));
            if (find(type.name()))
                throw std::logic_error("Duplicate catalogue name: " + std::string(type.name()));

            using Draft = ObjectDraft<W>;
            entries.push_back(ObjectType<W>(type, options, [defaults] {
                return Draft(std::make_unique<typename Draft::template TypedStorage<T>>(defaults));
            }));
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
