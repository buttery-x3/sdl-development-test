/**
 * @file
 * @brief Reusable, typed object configurations independent of a catalogue or live world.
 * @ingroup world
 */
#pragma once

#include "World.hpp"
#include "ObjectCapture.hpp"
#include <map>
#include <string_view>
#include <type_traits>

// A definition retains the concrete creation operation alongside its owned options.
namespace Framework
{
    /**
     * @brief Describe one object and instantiate it any number of times.
     * @ingroup world
     * @tparam W Destination world providing create<T>().
     * Copies own separate options. Resource references copy their IDs without loading.
     * Moving transfers the storage without relocating the options. Replacing or destroying
     * that storage invalidates borrowed property views. Live instances remain independent.
     * @code
     * using Definition = Framework::ObjectDefinition<Framework::World2D>;
     * auto original = Definition::create<Framework::Sprite>({
     *     .object = {.name = "Spark"}, .appearance = {.texture = {"particles/spark_2.png"}}
     * });
     * auto copy = original;
     * copy.properties().read("object").set(Framework::Object::nameProperty, std::string{"Copy"});
     * copy.instantiate(world);
     * @endcode
     */
    template<class W>
    class ObjectDefinition
    {
        friend W;
        static_assert(std::derived_from<W, World>, "An object definition requires a world");

        /// Operations that depend on the concrete object and its options.
        struct Storage
        {
            /// Release the concrete options through the common interface.
            virtual ~Storage() = default;
            /// @return Independent storage using the concrete options' copy constructor.
            virtual std::unique_ptr<Storage> clone() const = 0;
            /// @return Validated description of the object this definition creates.
            virtual const Reflection::Type& objectType() const = 0;
            /// @return Mutable view of the stored options.
            virtual Reflection::Value properties() = 0;
            /// @return Read-only view of the same options.
            virtual Reflection::Value properties() const = 0;
            /// @param world Destination owner.
            /// @return New live instance created through the world's normal path.
            virtual Object& instantiate(W& world) const = 0;
        };

        /**
         * @brief Keep the exact C++ type even when different objects use the same options type.
         * @tparam T Concrete world object.
         */
        template<class T>
        struct TypedStorage final : Storage
        {
            /// @param initial Values to copy into this definition.
            explicit TypedStorage(const typename T::Options& initial) : options(initial) {}

            /// @return A copy of the current values, including edits and unregistered members.
            std::unique_ptr<Storage> clone() const override { return std::make_unique<TypedStorage>(options); }
            /// @return Cached runtime description, independent of any catalogue entry.
            const Reflection::Type& objectType() const override { return World::objectType<T>(); }
            /// @return Editable reference to this definition's options.
            Reflection::Value properties() override { return Reflection::view(options); }
            /// @return Const access propagates through nested reflected members.
            Reflection::Value properties() const override { return Reflection::view(options); }
            /// @param world Owner responsible for identity, resource activation and visual registration.
            /// @return Borrowed instance whose lifetime belongs to the world.
            Object& instantiate(W& world) const override { return world.template create<T>(options); }

            typename T::Options options; ///< Owned settings, copied using ordinary C++ value semantics.
        };

        /// @param storage Exclusive storage for a validated concrete object type.
        explicit ObjectDefinition(std::unique_ptr<Storage> storage) : data(std::move(storage)) {}

        /// @return Concrete storage or throw if ownership has moved elsewhere.
        const Storage& storage() const
        {
            if (!data)
                throw std::logic_error("Cannot use a moved-from object definition");
            return *data;
        }

        std::unique_ptr<Storage> data; ///< Empty only after a move or copying a moved-from value.

        /// Each world family registers one capture operation per concrete reflected type.
        using Factory = ObjectDefinition (*)(const Object&);

        /// @return Process-local dispatch table. Only the world registers types, never the editor.
        static auto& factories()
        {
            static std::map<const Reflection::Type*, Factory> table;
            return table;
        }

        /**
         * @brief Remember the concrete type while the world still knows it at compile time.
         * @tparam T Object being created. Registration stores no instance data.
         */
        template<class T>
        static void registerCapture()
        {
            static const auto registration = factories().emplace(&World::objectType<T>(), &captureTyped<T>);
            (void)registration;
        }

        /**
         * @brief Build the mapping on first capture, then reuse it across instances and worlds.
         * @tparam T Exact concrete type registered by the world.
         * @param object Live instance selected by its runtime description.
         * @return Owned configuration. An explicit captureOptions hook supplies all options itself.
         */
        template<class T>
        static ObjectDefinition captureTyped(const Object& object)
        {
            using Options = typename T::Options;
            if constexpr (!std::is_copy_constructible_v<Options>)
                throw std::logic_error("Capture requires copyable options for " + std::string(object.reflectedType().name()));
            else if constexpr (requires { static_cast<Options (*)(const T&)>(&T::captureOptions); })
                return create<T>(T::captureOptions(dynamic_cast<const T&>(object)));
            else if constexpr (std::is_default_constructible_v<Options>)
            {
                auto definition = create<T>();
                static const ObjectCapture mapping(definition.objectType(), definition.optionsType());
                mapping.apply(Reflection::view(object), definition.properties());
                return definition;
            }
            else
                throw std::logic_error("Provide captureOptions for " + std::string(object.reflectedType().name()));
        }

    public:
        /**
         * @brief Snapshot one live object through its concrete type, even from a base reference.
         * @param object Published, non-retired object created by a compatible world.
         * @return Independent options with inactive resource IDs. The source is unchanged.
         * @throws std::logic_error For retired objects, unknown types or incomplete capture mappings.
         * @note Automatic capture starts with default options. Register structural groups as
         * members and share each authored value's PropertyDefinition with the live type.
         * Unregistered settings retain their defaults. For custom reconstruction a concrete T
         * can supply static Options captureOptions(const T&). No catalogue is required.
         * @code
         * const auto saved = Framework::ObjectDefinition<Framework::World2D>::capture(sprite);
         * saved.instantiate(preview);
         * @endcode
         */
        static ObjectDefinition capture(const Object& object)
        {
            if (object.world().find(object.id()) != &object)
                throw std::logic_error("Capture requires a live world object");
            const auto& type = object.reflectedType();
            const auto& table = factories();
            const auto found = table.find(&type);
            if (found == table.end())
                throw std::logic_error("No capture factory for " + std::string(type.name()) + " in this world type");
            return found->second(object);
        }

        /**
         * @brief Validate and copy typed settings without constructing an object or loading assets.
         * @tparam T Concrete reflected object supported by W.
         * @param options Initial settings. Omission uses T's C++ defaults, independent of any catalogue.
         * @return Reusable definition with no dependency on the caller's storage.
         * @throws std::logic_error For an invalid object description or unnamed options type.
         */
        template<std::derived_from<Object> T>
        static ObjectDefinition create(const typename T::Options& options = {})
        {
            static_assert(std::derived_from<W, typename T::WorldType>, "Incompatible world for this object");
            static_assert(!std::is_abstract_v<T>, "An object definition requires a concrete type");
            static_assert(std::is_copy_constructible_v<typename T::Options>, "Definitions require copyable options");

            const auto& type = World::objectType<T>();
            if (!Reflection::typeOf<typename T::Options>().hasExplicitName())
                throw std::logic_error("Missing reflected options name for " + std::string(type.name()));
            return ObjectDefinition(std::make_unique<TypedStorage<T>>(options));
        }

        /// @param other Definition whose current configuration to duplicate.
        ObjectDefinition(const ObjectDefinition& other) : data(other.data ? other.data->clone() : nullptr) {}

        /// @param other Replacement to copy before releasing the previous configuration.
        /// @return This definition, unchanged if copying fails.
        ObjectDefinition& operator=(const ObjectDefinition& other)
        {
            if (this != &other)
                data = other.data ? other.data->clone() : nullptr;
            return *this;
        }

        /// @param other Transfer the configuration without copying options.
        ObjectDefinition(ObjectDefinition&& other) noexcept = default;
        /// @param other Source whose storage replaces this configuration.
        /// @return This definition after the transfer.
        ObjectDefinition& operator=(ObjectDefinition&& other) noexcept = default;

        /// @return Explicit reflected object type name, independent of the editable instance name.
        std::string_view typeName() const { return objectType().name(); }
        /// @return Cached live object description, available before instantiation.
        const Reflection::Type& objectType() const { return storage().objectType(); }
        /// @return Cached description of the configuration, distinct from the live object's type.
        const Reflection::Type& optionsType() const { return *storage().properties().type(); }
        /// @return Editable borrowed view, or empty after a move.
        Reflection::Value properties() & { return data ? data->properties() : Reflection::Value{}; }
        /// @return Read-only borrowed view, or empty after a move.
        Reflection::Value properties() const & { return data ? storage().properties() : Reflection::Value{}; }
        /// A temporary definition cannot safely lend its options to a caller.
        Reflection::Value properties() const && = delete;

        /**
         * @brief Create a fresh live object without consuming or modifying the definition.
         * @param world Destination world. The definition may outlive it or be discarded immediately.
         * @return Borrowed object. Keep a handle for access across destruction sweeps.
         * @throws std::logic_error If the definition has been moved from.
         * @throws ResourceError If activating the live object's resources fails.
         */
        Object& instantiate(W& world) const { return storage().instantiate(world); }
    };
}
